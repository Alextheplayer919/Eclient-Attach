#!/usr/bin/env python3
"""Check migration of upstream module controls into the single-page menu."""
import re
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path
root = Path(__file__).resolve().parent.parent
archive = root / 'EClient_ImGui_1.21.111.zip'
prefix = 'EClient_ImGui/app/src/main/jni/'
menu = (root / 'astral-adapter/menu/module_menu.h').read_text()
with tempfile.TemporaryDirectory() as tmp:
    with zipfile.ZipFile(archive) as z:
        for name in z.namelist():
            if name.startswith(prefix): z.extract(name, tmp)
        upstream = z.read(prefix + 'menu.h').decode()
    jni = Path(tmp) / prefix
    subprocess.run([sys.executable, str(root / 'tools/prepare-astral-adapter.py'), str(jni)], check=True)
    transformed = (jni / 'menu.h').read_text()
    main = (jni / 'main.cpp').read_text()
    assert 'astral_gatyo_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource)' in main
    assert 'astral_gatyo_aura::applyPacket(a1)' in main
    assert 'astral_module_menu::drawShortcuts()' in main
    assert 'Java_com_mojang_minecraftpe_platforms_Platform2_getShortcutRects' in main
    assert 'Gatyo KillAura' in menu and 'Keybinds' in menu
    # Each resize starts from the current context's base style, not a static
    # first-use flag or already scaled sizes.
    assert 'astralBaseStyle = ImGui::GetStyle();' in main
    assert 'style = astralBaseStyle;' in main
    assert 'style.ScaleAllSizes(scaleGlobal * 3.5f * astralGuiScale)' in main
    assert 'astralAppliedGuiScale != astralGuiScale' in main
    generated_menu = (jni / 'module_menu.h').read_text()
    assert 'GUI scale' in generated_menu and 'Reset GUI scale' in generated_menu
    assert 'astral_panel::draw()' in transformed
    assert 'astral_arraylist::draw()' in transformed
    assert 'std::max(style.ScrollbarSize, 18.0f)' in main
    assert 'const astral::compat::PlacementArgs args{a0,a1,a2,a3,a4,a5,a6}' in main
    assert 'astral_combat_lab::placementExperiment(old_GameMode_FastBridge, args)' in main
    combat_row = generated_menu.split('static Module combat[] = {', 1)[1].split('};', 1)[0]
    assert combat_row.startswith('{"Crystal Aura",nullptr,CRYSTAL_AURA}')
    assert '{"Auto Totem",nullptr,AUTO_TOTEM}' in combat_row
    assert 'astral_gatyo_aura::crystalUI()' in generated_menu
    assert 'astral_gatyo_aura::crystalXUI()' in generated_menu
    assert '#define ASTRAL_COMBAT_LAB 1' in main
    assert 'Combat Console' not in generated_menu
    assert 'COMBAT_CONSOLE' not in generated_menu
    assert 'int (*old_GameMode_FastBridge)(int a1' not in main
    # Old test clutter remains absent from the base module menu.
    for removed in ('Practice target', 'Crystal break test', 'Inventory swap trace'):
        assert removed not in menu, removed
    for removed in ('astral_crystal_aura', 'astral_practice_target', 'astral_crystal_break_test',
                    'astral_combat_diagnostics', 'astralSwapConstructor', 'astralRequestAction', 'setCombatLogPath', 'SpecialMusic'):
        assert removed not in main, removed
    assert (jni / 'placement_forward.h').exists()
    assert (jni / 'preview_adapter.h').exists()
    assert 'astral_preview::draw(draw_list, CameraPos, currentFov, currentViewMatrix)' in transformed
    assert 'setPreviewAssets' in main
    assert 'cube_mesh.cpp' in (jni / 'Android.mk').read_text()
    assert 'texture_catalog.cpp' in (jni / 'Android.mk').read_text()
    assert '"Schematic Preview"' in menu

    resize = main.split('Platform2_resize(JNIEnv* env, jobject obj, jint width, jint height) {', 1)[1].split('void Patches()', 1)[0]
    assert 'static bool isLoaded' not in resize
    assert 'ImGui::PopItemWidth();' in generated_menu
    assert generated_menu.count('Based on E-Client source code by ZEFF.') == 1
    assert 'Pop Sound' in generated_menu
    for preview in ('PreviewTotem()', 'PreviewCrystals()', 'PreviewHit()', 'PreviewKill()'):
        assert f'astral_custom_sounds::{preview}' in generated_menu
    custom_sounds_src = (root / 'astral-adapter/audio/custom_sounds.h').read_text()
    for fn in ('PreviewTotem()', 'PreviewCrystals()', 'PreviewHit()', 'PreviewKill()'):
        assert fn in custom_sounds_src
    assert '"totem_pop"' in generated_menu and '"use_totem"' in generated_menu
    for label in ('Totem pop sound', 'Crystal sound', 'Hit sound', 'Kill sound'):
        assert label in generated_menu
    variables = (jni / 'variables.h').read_text()
    assert 'bool popSound = true;' in variables
    assert 'int popSoundTotem = 1;' in variables
    assert 'int popSoundCrystals = 0;' in variables
    assert 'int popSoundHit = 0;' in variables
    assert 'int popSoundKill = 0;' in variables
    assert 'cfg["popSound"] = popSound;' in variables
    assert 'popSoundTotem = ImClamp(cfg.value("popSoundTotem", popSoundTotem), 0, 4);' in variables
    assert 'popSoundCrystals = ImClamp(cfg.value("popSoundCrystals", popSoundCrystals), 0, 4);' in variables
    assert 'popSoundKill = ImClamp(cfg.value("popSoundKill", popSoundKill), 0, 4);' in variables
    assert '#include "custom_sounds.h"' in main
    assert (jni / 'custom_sounds.h').exists()
    assert not (jni / 'pop_sound.h').exists()
    assert (jni / 'EmbeddedSounds.h').exists()
    embedded = (jni / 'EmbeddedSounds.h').read_text()
    assert 'kEmbeddedSounds' in embedded and 'kEmbeddedSizes' in embedded
    for i in ('1', '2', '3', '4'):
        assert f'kSound{i}[]' in embedded
    android_mk = (jni / 'Android.mk').read_text()
    assert 'stb_vorbis.c' in android_mk
    assert '-laaudio' in android_mk
    assert (jni / 'third_party' / 'dr_libs' / 'dr_wav.h').exists()
    assert (jni / 'third_party' / 'dr_libs' / 'dr_mp3.h').exists()
    assert (jni / 'third_party' / 'stb' / 'stb_vorbis.c').exists()
    assert 'EmbeddedSounds.h' in custom_sounds_src
    assert 'ASTRAL_CUSTOM_SOUNDS_ENGINE' in custom_sounds_src
    pop_hook = (root / 'astral-adapter/gatyo-modules/gatyo_pop.h').read_text()
    assert 'WIHK KillAura' in menu and 'WIHK_AURA' in menu
    assert 'wihk_aura.h' in main or 'wihk_aura.h' in transformed
    assert 'astral_wihk_aura::tick(' in main
    assert 'astral_wihk_aura::applyPacket(a1);' in main
    assert 'astral_wihk_aura::applyLocal((LocalPlayer*)thiz);' in main
    assert 'astral_wihk_aura::drawRing(' in transformed
    assert (jni / 'wihk_aura.h').exists()
    assert 'AcNoteItemUse((void*)a1);' in main
    swallow = 'if (totemSound && astral_custom_sounds::Enabled())'
    assert pop_hook.count(swallow) == 1
    # The vanilla handler must only run as the fallback, after the swallow branch.
    assert pop_hook.index(swallow) < pop_hook.rindex('old_HandleLevelEvent(handler, source, packet);')
    assert 'astral_custom_sounds::TotemSound(false)' in pop_hook
    assert 'astral_custom_sounds::NoteDeath(runtimeId)' in pop_hook
    swallow_body = pop_hook.split(swallow, 1)[1].split('old_HandleLevelEvent', 1)[0]
    assert 'return;' in swallow_body  # the swallow branch exits only by returning
    assert 'old_HandleLevelEvent' not in swallow_body  # the vanilla handler never runs inside the swallow branch
    overlay = (root / 'astral-adapter/java/com/astral/host/AstralOverlay.java').read_text()
    assert 'AstralSound' not in overlay
    assert not (root / 'astral-adapter/java/com/astral/host/AstralSound.java').exists()
    injector = (root / 'tools/inject-astral-sounds.py').read_text()
    for name in ('poof.ogg', 'lolz.wav', 'totem_pop.ogg', 'use_totem.ogg', 'astral_sounds'):
        assert name in injector
    assert "'totem_pop.ogg', 'use_totem.ogg'" in injector  # required pool list
    for name in ('poof.ogg', 'lolz.wav', 'totem_pop.ogg', 'use_totem.ogg'):
        assert (root / 'astral-adapter/sounds' / name).exists()
    custom_sounds = (root / 'astral-adapter/audio/custom_sounds.h').read_text()
    assert 'astral_custom_sounds::NoteHurt(runtimeId)' in pop_hook
    assert 'NoteHurt' in custom_sounds and 'NoteAttackActor' in custom_sounds
    assert 'InstallHooks' in custom_sounds
    assert (jni / 'custom_sounds.h').exists()
    assert 'astral_custom_sounds::InstallHooks();' in main
    overlay = (root / 'astral-adapter/java/com/astral/host/AstralOverlay.java').read_text()
    assert 'E-Client source code by ZEFF' not in overlay
    assert 'switch (pageId)' not in transformed
    assert 'case 8:' not in transformed
    assert (jni / 'astral_config.h').exists() and (jni / 'astral_theme_gatyo.h').exists() and (jni / 'panel_gatyo.h').exists() and (jni / 'setting_desc.h').exists() and (jni / 'arraylist.h').exists() and (jni / 'hud_extras.h').exists()
    # Classic Board alternative layout: floating dark-blue windows selected from
    # Appearance -> ClickGUI layout; the Astral panel remains the default.
    panel = (jni / 'panel_gatyo.h').read_text()
    config = (jni / 'astral_config.h').read_text()
    assert 'DrawClassicBoard()' in panel and 'DrawClassicWindow(' in panel
    assert 'kClassicAccent' in panel and 'uiClassicLayout' in panel
    assert 'Astral panel' in panel and 'Classic board' in panel
    assert 'settingsPanel(module, kClassicAccent)' in panel
    assert 'ClickGUI layout' in panel
    assert 'uiClassicLayout = false;' in config and 'astralCfg["uiClassicLayout"]' in config
    assert 'uiClassicLayout = astralCfg.value("uiClassicLayout", uiClassicLayout);' in config
    assert 'astral_panel::draw()' in transformed and 'hud_extras.h' in (jni / 'menu_utils.h').read_text()
    assert 'astral_hud_extras::drawHud()' in transformed
    assert 'astral_hud_extras::drawWorldMarks' in transformed
    assert 'astral_hud_extras::noteTick()' in main
    assert 'static Module hud[]' in menu and 'LIST(7,hud)' in menu
    assert 'astral_item_counter::draw()' in transformed
    for added in ('Watermark', 'FPS Graph', 'Target HUD', 'Item Counter', 'Info Panel', 'Session HUD', 'Decimal coords',
                  'Waypoints', 'ESP Health Bar', 'ESP Health Gradient', 'Tracer Gradient', 'Unlimited FOV',
                  'Notifications', 'UI Animations', 'Keybinds'):
        assert '"' + added + '"' in menu, added
    assert 'case WATERMARK' in menu and 'case WAYPOINTS' in menu and 'case TARGET_HUD' in menu and 'case INFO_PANEL' in menu
    assert '"Classic"' not in menu
    # Module rows contain modules, not options or diagnostics; moved controls
    # remain available independently of the parent module's enabled state.
    rows = menu.split('static Module movement[]', 1)[1].split('static int selected', 1)[0]
    for option in ('Target Lock', 'Xray Caves', 'Xray Camera', 'Crystal test', 'Focused test', 'Crystal break test'):
        assert '"' + option + '"' not in rows, option
    assert 'ImGui::Checkbox("Target Lock", &targetLock)' in menu
    assert 'ImGui::Checkbox("Xray Caves", &xrayCaves)' in menu
    assert 'ImGui::Checkbox("Xray Camera (Third Person)", &xrayCam)' in menu
    assert 'Shared with KillAura and MobAura' in menu

    # Every upstream mob and ore option remains wired to the same variable.
    for group in ('Mob List', 'Xray'):
        if group == 'Mob List':
            section = upstream.split('BeginTabItem(OBFUSCATE("Mob List"))', 1)[1].split('ImGui::SetWindowFontScale(1.0)', 1)[0]
            names = re.findall(r'&\s*(no\w+)', section)
        else:
            section = upstream.split('BeginTabItem(OBFUSCATE("Xray"))', 1)[1].split('BeginTabItem(OBFUSCATE("Render"))', 1)[0]
            names = re.findall(r'&\s*(xray\w+)', section)
        assert names, group
        for name in names: assert re.search(r'&\s*' + re.escape(name) + r'\b', menu), (group, name)
print('Module migration checks passed')
