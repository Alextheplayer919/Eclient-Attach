import os, subprocess, sys, tempfile, zipfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
archive=root/'EClient_ImGui_1.21.111.zip'
prefix='EClient_ImGui/app/src/main/jni/'
with tempfile.TemporaryDirectory() as tmp:
    with zipfile.ZipFile(archive) as z:
        for name in z.namelist():
            if name.startswith(prefix):z.extract(name,tmp)
    jni=Path(tmp)/prefix
    env=dict(os.environ,ASTRAL_COMBAT_LAB='1')
    subprocess.run([sys.executable,str(root/'tools/prepare-astral-adapter.py'),str(jni)],check=True,env=env)
    main=(jni/'main.cpp').read_text();menu=(jni/'module_menu.h').read_text()
    assert 'astral_combat_lab::install()' in main
    assert 'astral_combat_lab::tick(thiz, myGameMode, playerPos, actors)' in main
    assert 'astral_combat_lab::cancelIfArmed()' in main
    assert 'astral_fake::tick(thiz, myLevel, myBlockSource, playerPos, actors)' in main
    assert 'astral_gatyo::tick(thiz, myLevel, myGameMode, myBlockSource, playerPos, CI, astralHasFakeTarget ? &astralFakeTarget : nullptr)' in main
    assert 'astral_fake::draw(draw_list' in (jni/'menu.h').read_text()
    assert (jni/'gatyo_combat.h').exists()
    assert (jni/'auto_use.h').exists() and (jni/'use_state.h').exists()
    assert 'astral_autouse::tick(thiz, myGameMode, CI)' in main
    assert 'Use trace: useItemOn called' in main
    assert 'Use hook: %s result=%d game=%d held=%d' in (jni/'auto_use.h').read_text()
    assert 'astral_autouse::busy()' in main and 'astral_gatyo::tryTotem(thiz)' in main
    assert '"Auto Use"' in menu and 'astral_autouse::ui()' in menu
    assert (jni/'quick_commands.h').exists()
    assert 'astral_quick_commands::flush()' in main
    assert 'Quick Commands' in menu and 'astral_quick_commands::ui()' in menu
    assert 'astral_gatyo_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource)' in main
    assert (jni/'item_counter.h').exists() and (jni/'item_counter_icons.h').exists()
    assert 'astral_item_counter::tick(player)' in main and 'astral_item_counter::draw()' in (jni/'menu.h').read_text()
    assert (jni/'target_viz.h').exists() and 'astral_target_viz::draw(draw_list' in (jni/'menu.h').read_text()
    assert 'astral_gatyo_aura::applyPacket(a1)' in main
    assert 'astral_gatyo_aura::applyLocal' in main
    assert 'astral_module_menu::drawShortcuts()' in main
    assert (jni/'gatyo_rotation.h').exists() and 'Gatyo KillAura' in menu
    assert '"Combat Lab"' not in menu and '"Crystal Aura"' in menu and '"Auto Totem"' in menu
    assert 'astral_gatyo_aura::crystalUI()' in menu and 'astral_gatyo_aura::crystalXUI()' in menu and 'astral_gatyo::totemUI()' in menu and (jni/'combat_lab.h').exists()
    transformed=(jni/'menu.h').read_text()
    assert 'astral_kyrie::draw()' in transformed
    assert (jni/'kyrie_clickgui.h').exists() and 'astralGameLoading' in main
    assert 'Combat Console' not in menu and 'COMBAT_CONSOLE' not in menu
    assert (jni/'astral_config.h').exists() and (jni/'panel_gatyo.h').exists() and (jni/'live_console.h').exists()
print('Combat lab opt-in preparation passed')
