#!/usr/bin/env python3
"""Special-edition overlay: install the Melody PC-port modules into a prepared Apollon tree.

Runs AFTER tools/prepare-apollon-adapter.py on the same jni directory. It adds
only the Melody port headers (apollon-adapter/melody/*) and the four call sites
that feed them, plus a "Melody" menu page. The standard client build never runs
this script, so the regular APK is unaffected.

Every replacement is anchor-checked: the script aborts rather than guess when
the prepared source does not look as expected.
"""
import shutil
import sys
from pathlib import Path

jni = Path(sys.argv[1])
root = Path(__file__).resolve().parent.parent
source = root / 'apollon-adapter' / 'melody'

main = jni / 'main.cpp'
menu = jni / 'menu.h'
main_text = main.read_text()
menu_text = menu.read_text()

# The combat-lab variant of the standard prepare rewrites the aura tick line
# and adds a Console page; detect which variant this tree carries.
combat_lab = 'case 8: eclient_combat_lab::drawConsole();' in menu_text


def patch(path, text, old, new, expect=1):
    if text.count(old) != expect:
        raise ValueError(f'unexpected occurrence count ({text.count(old)}, expected {expect}): {old[:100]!r} in {path.name}')
    path.write_text(text.replace(old, new))


def main_patch(old, new, expect=1):
    text = main.read_text()
    patch(main, text, old, new, expect)


def menu_patch(old, new, expect=1):
    text = menu.read_text()
    patch(menu, text, old, new, expect)


# 1. Install the Melody port headers (flat, like the other adapter files).
for name in ('melody_module.h', 'melody_sdk.h', 'melody_killaura.h', 'melody_fly.h', 'melody_integration.h'):
    shutil.copyfile(source / name, jni / name)

# 2. Includes: after quick_commands.h, i.e. inside the adapter include cluster,
# before menu.h — the Melody page renders from menu.h's switch.
main_patch(
    '#include "quick_commands.h"',
    '#include "quick_commands.h"\n'
    '#include "melody_module.h"\n'
    '#include "melody_sdk.h"\n'
    '#include "melody_killaura.h"\n'
    '#include "melody_fly.h"\n'
    '#include "melody_integration.h"',
)

# 3. Fly: tick right after the tree's fly tick in the NormalTick helper, before
# the original tick consumes velocity (same slot as the tree's own fly modules).
main_patch(
    '        eclient_bypass_fly::FlyOnNormalTick(player);',
    '        eclient_bypass_fly::FlyOnNormalTick(player);\n'
    '        eclient_melody::flyTick(player);',
)

# 4. World exit / menu / panic / death cleanup, alongside the other modules.
main_patch(
    '} else { eclient_bypass_fly::reset(); eclient_gatyo_aura::reset(); }',
    '} else { eclient_bypass_fly::reset(); eclient_gatyo_aura::reset(); eclient_melody::reset(); }',
)

# 5. Killaura: feed the shared actor list at the aura site. The combat-lab
# variant runs the melody aura after the combat-lab tick; the plain variant
# runs it after the gatyo aura tick.
if combat_lab:
    main_patch(
        'eclient_combat_lab::tick(thiz, myGameMode, playerPos, actors);',
        'eclient_combat_lab::tick(thiz, myGameMode, playerPos, actors);\n'
        '    eclient_melody::auraTick(thiz, myLevel, myGameMode, actors, playerPos);',
    )
else:
    main_patch(
        'eclient_gatyo_aura::tick(thiz, myLevel, myGameMode, actors);',
        'eclient_gatyo_aura::tick(thiz, myLevel, myGameMode, actors);\n'
        '    eclient_melody::auraTick(thiz, myLevel, myGameMode, actors, playerPos);',
    )

# 6. Silent rotations: write the published rotation into the auth packet right
# after the tree's aura packet writer, same offsets (0x2c/0x30/0x40).
main_patch(
    'eclient_gatyo_aura::applyPacket(a1);',
    'eclient_gatyo_aura::applyPacket(a1);\n'
    '    eclient_melody::authPacket(a1);',
)

# 7. Menu page: "Melody" button (pageId 9) and its case in the page switch.
if combat_lab:
    menu_patch(
        '        if (ImGui::Button("Console")) pageId = 8;',
        '        if (ImGui::Button("Console")) pageId = 8;\n'
        '        style.Colors[ImGuiCol_Button] = pageId == 9 ? ImVec4(0.00f, 0.70f, 0.30f, 1.00f) : ImVec4(0, 0, 0, 0);\n'
        '        style.Colors[ImGuiCol_ButtonHovered] = style.Colors[ImGuiCol_Button];\n'
        '        if (ImGui::Button("Melody")) pageId = 9;',
    )
    menu_patch(
        '            case 8: eclient_combat_lab::drawConsole(); break;',
        '            case 8: eclient_combat_lab::drawConsole(); break;\n'
        '            case 9: eclient_melody::ui(); break;',
    )
else:
    menu_patch(
        '\t\tif (ImGui::Button(OBFUSCATE("Info"))) pageId = 7;',
        '\t\tif (ImGui::Button(OBFUSCATE("Info"))) pageId = 7;\n'
        '        style.Colors[ImGuiCol_Button] = pageId == 9 ? ImVec4(0.00f, 0.70f, 0.30f, 1.00f) : ImVec4(0, 0, 0, 0);\n'
        '        style.Colors[ImGuiCol_ButtonHovered] = style.Colors[ImGuiCol_Button];\n'
        '        if (ImGui::Button("Melody")) pageId = 9;',
    )
    menu_patch(
        '        if (!eclient_module_menu::page(pageId)) switch (pageId) {',
        '        if (!eclient_module_menu::page(pageId)) switch (pageId) {\n'
        '            case 9: eclient_melody::ui(); break;',
    )

# 8. Module lists: register the ported modules in the Combat and Movement
# lists themselves (a nullptr toggle opens the settings panel, like the Gatyo
# KillAura row). module_menu.h is included BEFORE the melody headers in
# main.cpp, so the dispatch needs forward declarations here and non-static
# definitions in melody_integration.h.
mm = jni / 'module_menu.h'
mm_text = mm.read_text()
if combat_lab:
    patch(mm, mm_text,
          'CRYSTAL_AURA_TEST, AUTO_TOTEM_TEST, FAKE_PLAYER_TEST, AUTO_USE_TEST };',
          'CRYSTAL_AURA_TEST, AUTO_TOTEM_TEST, FAKE_PLAYER_TEST, AUTO_USE_TEST, MELODY_KILL_AURA, MELODY_FLY };')
else:
    patch(mm, mm_text,
          'CONFIG, SHORTCUTS, SHORTCUT_UP, SHORTCUT_DOWN, SCHEMATIC_PREVIEW, QUICK_COMMANDS };',
          'CONFIG, SHORTCUTS, SHORTCUT_UP, SHORTCUT_DOWN, SCHEMATIC_PREVIEW, QUICK_COMMANDS, MELODY_KILL_AURA, MELODY_FLY };')
mm_text = mm.read_text()
patch(mm, mm_text,
      '{"Anti Bot",&antiBot,SIMPLE}};',
      '{"Anti Bot",&antiBot,SIMPLE},{"Melody KillAura",nullptr,MELODY_KILL_AURA}};')
mm_text = mm.read_text()
patch(mm, mm_text,
      '{"Strafe",&strafe,SIMPLE},{"No Drowning",&offDrown,SIMPLE}',
      '{"Strafe",&strafe,SIMPLE},{"No Drowning",&offDrown,SIMPLE},{"Melody Fly",nullptr,MELODY_FLY}')
mm_text = mm.read_text()
# The declaration must be at GLOBAL scope: module_menu.h wraps everything in
# namespace eclient_module_menu, and a nested declaration would create
# eclient_module_menu::eclient_melody::killauraUI — a symbol that never
# exists (the first CI failure was exactly that undefined reference).
patch(mm, mm_text,
      'static bool page(int category) {',
      '}\n'
      'namespace eclient_melody { void killauraUI(); void flyUI(); }\n'
      'namespace eclient_module_menu {\n'
      'static bool page(int category) {')
mm_text = mm.read_text()
patch(mm, mm_text,
      '    if (m.settings == QUICK_COMMANDS) eclient_quick_commands::ui();',
      '    if (m.settings == MELODY_KILL_AURA) eclient_melody::killauraUI();\n'
      '    else if (m.settings == MELODY_FLY) eclient_melody::flyUI();\n'
      '    else if (m.settings == QUICK_COMMANDS) eclient_quick_commands::ui();')

print('Melody special-edition overlay applied'
      + (' (combat-lab variant)' if combat_lab else ' (plain variant)'))
