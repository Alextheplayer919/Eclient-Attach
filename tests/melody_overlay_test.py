"""Overlay test for the Melody special edition.

Runs the standard prepare (both combat-lab variants) on a fresh extraction of
the pinned Apollon archive, then applies tools/prepare-special-edition.py and
asserts the Melody port is installed where expected. This is what guarantees
the overlay's anchors match the prepared tree before any device build.
"""
import os
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
archive = root / 'Apollon_Client_ImGui_v4.62_1.21.111 (3).zip'
prefix = 'Apollon_Client_ImGui/app/src/main/jni/'
MELODY_FILES = ('melody_module.h', 'melody_sdk.h', 'melody_killaura.h', 'melody_fly.h', 'melody_integration.h')


def extract_jni(tmp: str) -> Path:
    with zipfile.ZipFile(archive) as z:
        for name in z.namelist():
            if name.startswith(prefix):
                z.extract(name, tmp)
    return Path(tmp) / prefix


def run(script: str, jni: Path, env_extra: dict) -> None:
    env = dict(os.environ, **env_extra)
    subprocess.run([sys.executable, str(root / 'tools' / script), str(jni)], check=True, env=env)


def assert_overlay(jni: Path, combat_lab: bool) -> None:
    main = (jni / 'main.cpp').read_text()
    menu = (jni / 'menu.h').read_text()

    for name in MELODY_FILES:
        assert (jni / name).exists(), name

    # Includes, installed before menu.h in the same translation unit.
    assert '#include "melody_integration.h"' in main
    assert main.index('#include "melody_module.h"') < main.index('#include "menu.h"')

    # Fly: tick after the tree's fly tick, reset on world exit.
    assert '        eclient_bypass_fly::FlyOnNormalTick(player);\n        eclient_melody::flyTick(player);' in main
    assert '} else { eclient_bypass_fly::reset(); eclient_gatyo_aura::reset(); eclient_melody::reset(); }' in main

    # Killaura: fed at the aura site, in the right variant.
    if combat_lab:
        assert ('eclient_combat_lab::tick(thiz, myGameMode, playerPos, actors);\n'
                '    eclient_melody::auraTick(thiz, myLevel, myGameMode, actors, playerPos);') in main
        assert main.count('eclient_melody::auraTick(thiz') == 1
    else:
        assert ('eclient_gatyo_aura::tick(thiz, myLevel, myGameMode, actors);\n'
                '    eclient_melody::auraTick(thiz, myLevel, myGameMode, actors, playerPos);') in main

    # Silent rotations: packet writer installed after the aura packet writer.
    assert ('eclient_gatyo_aura::applyPacket(a1);\n'
            '    eclient_melody::authPacket(a1);') in main

    # Menu: Melody button and its page case.
    assert 'if (ImGui::Button("Melody")) pageId = 9;' in menu
    assert 'case 9: eclient_melody::ui(); break;' in menu
    if combat_lab:
        assert 'case 8: eclient_combat_lab::drawConsole(); break;' in menu
    else:
        assert 'eclient_combat_lab::drawConsole' not in menu

    # Module lists: the ported modules registered in Combat/Movement, with the
    # forward declarations and settings-panel dispatch in module_menu.h.
    mm = (jni / 'module_menu.h').read_text()
    assert 'MELODY_KILL_AURA, MELODY_FLY };' in mm
    assert '{"Melody KillAura",nullptr,MELODY_KILL_AURA}' in mm
    assert '{"Melody Fly",nullptr,MELODY_FLY}' in mm
    assert ('}\nnamespace eclient_melody { void killauraUI(); void flyUI(); }\n'
            'namespace eclient_module_menu {') in mm
    assert ('if (m.settings == MELODY_KILL_AURA) eclient_melody::killauraUI();\n'
            '    else if (m.settings == MELODY_FLY) eclient_melody::flyUI();') in mm

    # The standard prepare output is otherwise intact.
    assert 'eclient_gatyo_aura::applyLocal' in main
    assert 'eclient_module_menu::drawShortcuts()' in main


with tempfile.TemporaryDirectory() as tmp:
    jni = extract_jni(tmp)
    run('prepare-apollon-adapter.py', jni, {'ECLIENT_COMBAT_LAB': '1'})
    run('prepare-special-edition.py', jni, {})
    assert_overlay(jni, combat_lab=True)

with tempfile.TemporaryDirectory() as tmp:
    jni = extract_jni(tmp)
    run('prepare-apollon-adapter.py', jni, {'ECLIENT_COMBAT_LAB': '0'})
    run('prepare-special-edition.py', jni, {})
    assert_overlay(jni, combat_lab=False)

print('Melody special-edition overlay test passed (combat-lab on and off)')
