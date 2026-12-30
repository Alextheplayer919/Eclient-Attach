#!/usr/bin/env python3
"""Check migration of upstream module controls into the single-page menu."""
import re
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path
root = Path(__file__).resolve().parent.parent
archive = root / 'Apollon_Client_ImGui_v4.62_1.21.111 (3).zip'
prefix = 'Apollon_Client_ImGui/app/src/main/jni/'
menu = (root / 'apollon-adapter/menu/module_menu.h').read_text()
with tempfile.TemporaryDirectory() as tmp:
    with zipfile.ZipFile(archive) as z:
        for name in z.namelist():
            if name.startswith(prefix): z.extract(name, tmp)
        upstream = z.read(prefix + 'menu.h').decode()
    jni = Path(tmp) / prefix
    subprocess.run([sys.executable, str(root / 'tools/prepare-apollon-adapter.py'), str(jni)], check=True)
    transformed = (jni / 'menu.h').read_text()
    main = (jni / 'main.cpp').read_text()
    assert 'eclient_gatyo_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource)' in main
    assert 'eclient_gatyo_aura::applyPacket(a1)' in main
    assert 'eclient_module_menu::drawShortcuts()' in main
    assert 'Java_com_mojang_minecraftpe_platforms_Platform2_getShortcutRects' in main
    assert 'Gatyo KillAura' in menu and 'Shortcuts' in menu
    # Each resize starts from the current context's base style, not a static
    # first-use flag or already scaled sizes.
    assert 'eclientBaseStyle = ImGui::GetStyle();' in main
    assert 'style = eclientBaseStyle;' in main
    assert 'style.ScaleAllSizes(scaleGlobal * 3.5f * eclientGuiScale)' in main
    assert 'eclientAppliedGuiScale != eclientGuiScale' in main
    assert 'ClickGUI scale' in transformed and 'Reset GUI scale' in transformed
    assert 'screenWidth / 2.5f * eclientGuiScale' in transformed
    assert 'calcResX * 150 * eclientGuiScale' in transformed
    assert 'std::max(style.ScrollbarSize, 18.0f)' in main
    assert 'const eclient::compat::PlacementArgs args{a0,a1,a2,a3,a4,a5,a6}' in main
    assert 'eclient_combat_lab::placementExperiment(old_GameMode_FastBridge, args)' in main
    generated_menu = (jni / 'module_menu.h').read_text()
    combat_row = generated_menu.split('static Module combat[] = {', 1)[1].split('};', 1)[0]
    assert combat_row.startswith('{"Crystal Aura",nullptr,CRYSTAL_AURA_TEST}')
    assert '{"Auto Totem",nullptr,AUTO_TOTEM_TEST}' in combat_row
    assert 'eclient_gatyo::crystalUI()' in generated_menu
    assert '#define ECLIENT_COMBAT_LAB 1' in main
    assert 'ImGui::Button("Console")' in transformed
    assert 'int (*old_GameMode_FastBridge)(int a1' not in main
    # Old test clutter remains absent from the base module menu.
    for removed in ('Practice target', 'Crystal break test', 'Inventory swap trace'):
        assert removed not in menu, removed
    for removed in ('eclient_crystal_aura', 'eclient_practice_target', 'eclient_crystal_break_test',
                    'eclient_combat_diagnostics', 'eclientSwapConstructor', 'eclientRequestAction', 'setCombatLogPath', 'SpecialMusic'):
        assert removed not in main, removed
    assert (jni / 'placement_forward.h').exists()
    assert (jni / 'preview_adapter.h').exists()
    assert 'eclient_preview::draw(draw_list, CameraPos, currentFov, currentViewMatrix)' in transformed
    assert 'setPreviewAssets' in main
    assert 'cube_mesh.cpp' in (jni / 'Android.mk').read_text()
    assert 'texture_catalog.cpp' in (jni / 'Android.mk').read_text()
    assert '"Schematic Preview"' in menu

    resize = main.split('Platform2_resize(JNIEnv* env, jobject obj, jint width, jint height) {', 1)[1].split('void Patches()', 1)[0]
    assert 'static bool isLoaded' not in resize
    assert 'ImGui::PopItemWidth();' in transformed
    assert transformed.count('Based on Apollon source code by ZEFF.') == 1
    overlay = (root / 'apollon-adapter/java/com/rubidiumclient/host/ApollonOverlay.java').read_text()
    assert 'Apollon source code by ZEFF' not in overlay
    for category in (0, 1, 2, 4, 6):
        assert not re.search(r'case\s+' + str(category) + r'\s*:', transformed), category
    for category in (3, 5, 7): assert re.search(r'case\s+' + str(category) + r'\s*:', transformed), category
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
