"""Build-time wiring for the Kyrie ClickGUI.

prepare-astral-adapter.py imports check-astral-target.py while it transforms the
staged JNI tree. That module calls register() here; the callback runs at process
exit, after prepare has written main.cpp, menu.h and module_menu.h, and connects
the new astral-adapter/menu/kyrie_clickgui.h as the default ClickGUI.

Wires:
  * copies kyrie_clickgui.h into the staged JNI tree;
  * includes it and routes menu.h's ClickGUI draw + main.cpp's touch rectangle
    to astral_kyrie;
  * records the current Minecraft screen name in astralGameLoading so the GUI
    stays hidden on loading/saving screens;
  * exposes the search bar / results touch rectangles to the Java overlay.
"""
import atexit
import shutil
import sys
from pathlib import Path


def _replace_once(path: Path, old: str, new: str) -> None:
    text = path.read_text()
    if new in text:
        return
    if text.count(old) != 1:
        raise ValueError(f'kyrie wire: expected one occurrence in {path.name}: {old[:80]!r}')
    path.write_text(text.replace(old, new, 1))


def apply() -> None:
    if len(sys.argv) < 2:
        return
    jni = Path(sys.argv[1])
    main_cpp = jni / 'main.cpp'
    menu_h = jni / 'menu.h'
    module_menu = jni / 'module_menu.h'
    if not (main_cpp.exists() and menu_h.exists() and module_menu.exists()):
        return
    if 'astralBaseStyle' not in main_cpp.read_text():
        return  # Not the Astral adapter tree.

    source = Path(__file__).resolve().parent.parent / 'astral-adapter' / 'menu' / 'kyrie_clickgui.h'
    shutil.copyfile(source, jni / 'kyrie_clickgui.h')

    _replace_once(main_cpp,
                  '#include "panel_gatyo.h"',
                  '#include "panel_gatyo.h"\n#include "kyrie_clickgui.h"')
    _replace_once(main_cpp,
                  'static std::atomic<int> astralX{0}, astralY{0}, astralW{0}, astralH{0};',
                  'static std::atomic<int> astralX{0}, astralY{0}, astralW{0}, astralH{0};\n'
                  'static std::atomic<bool> astralGameLoading{true};')
    _replace_once(main_cpp,
                  '\tstd::string currentScreenName = thiz->getScreenName();',
                  '\tstd::string currentScreenName = thiz->getScreenName();\n'
                  '\tastralGameLoading.store(currentScreenName.find("loading") != std::string::npos || '
                  'currentScreenName.find("saving_") != std::string::npos || '
                  'currentScreenName.find("progress_screen") != std::string::npos);')
    _replace_once(main_cpp,
                  'astral_panel::bounds(bx, by, bw, bh);',
                  'astral_kyrie::bounds(bx, by, bw, bh);')
    _replace_once(menu_h, 'astral_panel::draw();', 'astral_kyrie::draw();')

    text = module_menu.read_text()
    if 'g_kyrieExtraRects' not in text:
        if text.count('namespace astral_module_menu {') != 1 or text.count('loadShortcuts();std::string rects;') != 1:
            raise ValueError('kyrie wire: unexpected module_menu source')
        text = text.replace('namespace astral_module_menu {',
                            'static std::string g_kyrieExtraRects;\nnamespace astral_module_menu {', 1)
        text = text.replace('loadShortcuts();std::string rects;',
                            'loadShortcuts();std::string rects=g_kyrieExtraRects;', 1)
        module_menu.write_text(text)


def register() -> None:
    atexit.register(apply)
