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
    env=dict(os.environ,ECLIENT_COMBAT_LAB='1')
    subprocess.run([sys.executable,str(root/'tools/prepare-eclient-adapter.py'),str(jni)],check=True,env=env)
    main=(jni/'main.cpp').read_text();menu=(jni/'module_menu.h').read_text()
    assert 'eclient_combat_lab::install()' in main
    assert 'eclient_combat_lab::tick(thiz, myGameMode, playerPos, actors)' in main
    assert 'eclient_combat_lab::cancelIfArmed()' in main
    assert 'eclient_fake::tick(thiz, myLevel, myBlockSource, playerPos, actors)' in main
    assert 'eclient_gatyo::tick(thiz, myLevel, myGameMode, myBlockSource, playerPos, CI, eclientHasFakeTarget ? &eclientFakeTarget : nullptr)' in main
    assert 'eclient_fake::draw(draw_list' in (jni/'menu.h').read_text()
    assert (jni/'gatyo_combat.h').exists()
    assert (jni/'auto_use.h').exists() and (jni/'use_state.h').exists()
    assert 'eclient_autouse::tick(thiz, myGameMode, CI)' in main
    assert 'Use trace: useItemOn called' in main
    assert 'Use hook: %s result=%d game=%d held=%d' in (jni/'auto_use.h').read_text()
    assert 'eclient_autouse::busy()' in main and 'eclient_gatyo::tryTotem(thiz)' in main
    assert '"Auto Use"' in menu and 'eclient_autouse::ui()' in menu
    assert (jni/'quick_commands.h').exists()
    assert 'eclient_quick_commands::flush()' in main
    assert 'Quick Commands' in menu and 'eclient_quick_commands::ui()' in menu
    assert 'eclient_gatyo_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource)' in main
    assert (jni/'item_counter.h').exists() and (jni/'item_counter_icons.h').exists()
    assert 'eclient_item_counter::tick(player)' in main and 'eclient_item_counter::draw()' in (jni/'menu.h').read_text()
    assert (jni/'target_viz.h').exists() and 'eclient_target_viz::draw(draw_list' in (jni/'menu.h').read_text()
    assert 'eclient_gatyo_aura::applyPacket(a1)' in main
    assert 'eclient_gatyo_aura::applyLocal' in main
    assert 'eclient_module_menu::drawShortcuts()' in main
    assert (jni/'gatyo_rotation.h').exists() and 'Gatyo KillAura' in menu
    assert '"Combat Lab"' not in menu and '"Crystal Aura"' in menu and '"Auto Totem"' in menu
    assert 'eclient_gatyo::crystalUI()' in menu and 'eclient_gatyo::totemUI()' in menu and (jni/'combat_lab.h').exists()
    transformed=(jni/'menu.h').read_text()
    assert 'eclient_panel::draw()' in transformed
    assert 'Combat Console' in menu and 'eclient_combat_lab::drawConsole();' in menu
    assert (jni/'astral_config.h').exists() and (jni/'panel_gatyo.h').exists() and (jni/'live_console.h').exists()
print('Combat lab opt-in preparation passed')
