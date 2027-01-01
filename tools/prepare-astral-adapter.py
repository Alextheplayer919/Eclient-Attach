#!/usr/bin/env python3
"""Apply the minimal in-process adapter to a temporary copy of Astral."""
import importlib.util
import os
import sys
from pathlib import Path

jni = Path(sys.argv[1])
p = jni / 'main.cpp'
s = p.read_text()
def replace(old, new):
    global s
    if s.count(old) != 1:
        raise ValueError(f'expected one source occurrence, got {s.count(old)}: {old[:100]!r}')
    s = s.replace(old, new, 1)
replace('#include <jni.h>', '#include <jni.h>\n#include <atomic>\n#include <android/log.h>')
# The upstream table's UnlockMarket (0x76CF620) is not an Entitlement vtable
# slot in the target library; the 1.21.111 table from libHope.so (Discord)
# corrects it to 0x76CF618 (slot 4). Keep the shipped hook on that address.
# The upstream crash-dump file name carries the old brand; ship it as Astral_log.txt.
chams = jni / 'Chams.h'
if chams.exists():
    c_text = chams.read_text()
    c_text = c_text.replace('/sdcard/Download/!E-Client_log.txt', '/sdcard/Download/Astral_log.txt', 1)
    chams.write_text(c_text)

offsets_path = jni / 'offsets.h'
offsets_text = offsets_path.read_text()
old_unlock = 'UnlockMarket = 0x76CF620'
if offsets_text.count(old_unlock) != 1:
    raise ValueError('expected one upstream UnlockMarket entry')
offsets_path.write_text(offsets_text.replace(old_unlock, 'UnlockMarket = 0x76CF618', 1))
# Keep an unscaled style for each new ImGui context. The upstream static
# isLoaded flag outlives destroyed contexts and causes tiny controls after a
# remount; scale afresh on every valid resize without compounding the scale.
replace('\tembraceTheDarkness();', '\tembraceTheDarkness();\n    astralConfigInit();\n    astralBaseStyle = ImGui::GetStyle();\n    astralAppliedGuiScale = -1.0f;')
replace('''\tstatic bool isLoaded = false;
\tif (!isLoaded) {
\t\tImGuiStyle& style = ImGui::GetStyle();
\t    scaleGlobal = calculateResolutionScale(screenWidth, screenHeight, 2480, 1116);
\t\tcalcResX = calculateResolutionX(screenWidth, 2480);
\t    style.ScaleAllSizes(scaleGlobal * 3.5);
        io.FontGlobalScale = scaleGlobal;
\t\tstyle.WindowBorderSize                  = scaleGlobal * 2;
        style.ChildBorderSize                   = scaleGlobal * 2;
        style.PopupBorderSize                   = scaleGlobal * 2;
        style.FrameBorderSize                   = scaleGlobal * 2;
        style.TabBorderSize                     = scaleGlobal * 2;
\t\tisLoaded = true;
\t}''', '''    if (screenWidth > 0 && screenHeight > 0) {
        ImGuiStyle& style = ImGui::GetStyle();
        style = astralBaseStyle;
        scaleGlobal = calculateResolutionScale(screenWidth, screenHeight, 2480, 1116);
        calcResX = calculateResolutionX(screenWidth, 2480);
        style.ScaleAllSizes(scaleGlobal * 3.5f * astralGuiScale);
        io.FontGlobalScale = scaleGlobal * astralGuiScale;
        astralAppliedGuiScale = astralGuiScale;
        style.WindowBorderSize = style.ChildBorderSize = style.PopupBorderSize = scaleGlobal * 2;
        style.FrameBorderSize = style.TabBorderSize = scaleGlobal * 2;
        // Scrollbars must remain usable on a touchscreen after context recreation.
        style.ScrollbarSize = std::max(style.ScrollbarSize, 18.0f);
        style.GrabMinSize = std::max(style.GrabMinSize, 18.0f);
    }''')
# JNI escapes underscores in Java method names as _1. Rename both the forward
# declaration and definition, otherwise Android cannot resolve imgui_Shutdown.
old_jni = 'Java_com_mojang_minecraftpe_platforms_Platform2_imgui_Shutdown'
if s.count(old_jni) != 2:
    raise ValueError('unexpected imgui_Shutdown JNI declaration count')
s = s.replace(old_jni, 'Java_com_mojang_minecraftpe_platforms_Platform2_imgui_1Shutdown')
replace('bool g_Initialized = false;', '''bool g_Initialized = false;
static ImGuiStyle astralBaseStyle;
static float astralGuiScale = 1.0f, astralAppliedGuiScale = -1.0f;
static std::atomic<int> astralX{0}, astralY{0}, astralW{0}, astralH{0};''')
replace('        removeDirectory(oxorany("/data/data/") + GameName + oxorany("/app_lib"));\n        saveConfig(oxorany("/data/data/") + GameName + oxorany("/xal/config.json"));', '''        static auto lastSave = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        if (now - lastSave >= std::chrono::seconds(5)) {
            std::error_code dirError;
            fs::create_directories(oxorany("/data/data/") + GameName + oxorany("/xal"), dirError);
            saveConfig(oxorany("/data/data/") + GameName + oxorany("/xal/config.json"));
            lastSave = now;
        }''')
# Scale is applied from an unscaled base style, before starting the next frame.
replace('        ImGui_ImplOpenGL3_NewFrame();', """        if (screenWidth > 0 && screenHeight > 0 && astralAppliedGuiScale != astralGuiScale) {
            ImGuiStyle& style = ImGui::GetStyle();
            style = astralBaseStyle;
            style.ScaleAllSizes(scaleGlobal * 3.5f * astralGuiScale);
            io.FontGlobalScale = scaleGlobal * astralGuiScale;
            style.ScrollbarSize = std::max(style.ScrollbarSize, 18.0f);
            style.GrabMinSize = std::max(style.GrabMinSize, 18.0f);
            astralAppliedGuiScale = astralGuiScale;
        }
        ImGui_ImplOpenGL3_NewFrame();""")
replace('        BeginDraw();', '''        BeginDraw();
        astral_module_menu::drawShortcuts();
        {
            int bx = 0, by = 0, bw = 0, bh = 0;
            astral_panel::bounds(bx, by, bw, bh);
            astralX.store(bx); astralY.store(by); astralW.store(bw); astralH.store(bh);
        }''')
# Queue touch transitions on the GL thread for ImGui's event processing: directly
# changing MouseDown can collapse a fast DOWN+UP into a single invisible tap.
replace("\tio.MousePos = ImVec2(PosX, PosY);\n\tio.MouseDown[0] = down;", "\tio.AddMousePosEvent(PosX, PosY);\n\tio.AddMouseButtonEvent(0, down);")
# astral_custom_sounds plays embedded PCM natively through AAudio; no Java cache needed anymore.
replace('#include "menu_utils.h"', '#include "menu_utils.h"\n#include "fly2_adapter.h"\n#include "gatyo_bypass_fly.h"\n#include "placement_forward.h"\n#include "gatyo_aura.h"\n#include "wihk_aura.h"\n#include "gatyo_chat.h"\n#include "custom_sounds.h"\n#include "gatyo_pop.h"\n#include "gatyo_norender.h"\n#include "module_menu.h"')
replace('#include "gatyo_norender.h"\n#include "module_menu.h"', '#include "gatyo_norender.h"\n#include "item_counter.h"\n#include "module_menu.h"')
replace('#include "gatyo_aura.h"', '#include "gatyo_aura.h"\n#include "target_viz.h"')
replace('#include "module_menu.h"', '#include "module_menu.h"\nextern "C" JNIEXPORT void JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_setFly2LogPath(JNIEnv* env, jclass, jstring path) { if (!path) return; const char* chars = env->GetStringUTFChars(path, nullptr); if (chars) { astral_fly2_adapter::setLogPath(chars); env->ReleaseStringUTFChars(path, chars); } }')
replace('#include "module_menu.h"', '#include "preview_adapter.h"\n#include "quick_commands.h"\n#include "module_menu.h"')
replace('#include "module_menu.h"', '''#include "module_menu.h"
extern "C" JNIEXPORT jint JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_takeCommandEdit(JNIEnv*, jclass) { return astral_quick_commands::editRequest.exchange(-1); }
extern "C" JNIEXPORT jstring JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_getCommandEditText(JNIEnv* env, jclass, jint index) { auto text=astral_quick_commands::editText(index); return env->NewStringUTF(text.c_str()); }
extern "C" JNIEXPORT void JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_submitCommandEdit(JNIEnv* env, jclass, jint index, jstring value) { if(!value)return; auto text=env->GetStringUTFChars(value,nullptr); if(text){astral_quick_commands::submitEdit(index,text);env->ReleaseStringUTFChars(value,text);} }''')
replace('#include "module_menu.h"', '#include "module_menu.h"\nextern "C" JNIEXPORT void JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_setPreviewAssets(JNIEnv* env, jclass, jobject assets) { astral_preview::setAssets(env, assets); }')
replace('#include "module_menu.h"', '#include "module_menu.h"\nextern "C" JNIEXPORT jstring JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_getShortcutRects(JNIEnv* env, jclass) { auto rects=astral_module_menu::getShortcutRects(); return env->NewStringUTF(rects.c_str()); }')
replace('#include "module_menu.h"', '''#include "module_menu.h"
extern "C" JNIEXPORT jint JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_takeSearchEdit(JNIEnv*, jclass) { return astral_panel::takeSearchEdit(); }
extern "C" JNIEXPORT jstring JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_getSearchEditText(JNIEnv* env, jclass) { auto text=astral_panel::searchEditText(); return env->NewStringUTF(text.c_str()); }
extern "C" JNIEXPORT void JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_submitSearchEdit(JNIEnv* env, jclass, jstring value) { if(!value)return; auto text=env->GetStringUTFChars(value,nullptr); if(text){astral_panel::submitSearchEdit(text);env->ReleaseStringUTFChars(value,text);} }''')
replace('#include "module_menu.h"', '#include "module_menu.h"\n#include "arraylist.h"\n#include "astral_config.h"\n#include "astral_theme_gatyo.h"\n#include "panel_gatyo.h"')
replace('#include "panel_gatyo.h"', '#include "panel_gatyo.h"\n#include "gl_reset.h"\n#include "blockactor_crash_guard.h"')
# Anti-crash for block-entity rendering: install inside hack_thread, right after the
# pop-counter hooks, so it rides the same target-validation gate.
# Run cleanup even on Astral's early panic/menu/death exits. The original
# tick runs first so its Creative Fly bookkeeping cannot undo Fly2 this frame.
normal_start = s.index('void *NormalTick(LocalPlayer *thiz) {')
normal_end = s.index('\nvoid *(*old_PlayerAuthInputPacket)', normal_start)
normal = s[normal_start:normal_end]
if normal.count('return old_NormalTick(thiz);') != 4:
    raise ValueError('unexpected Astral NormalTick exits')
normal = normal.replace('return old_NormalTick(thiz);', 'return astralFly2TickAndReturn(thiz, false);', 3)
normal = normal.replace('return old_NormalTick(thiz);', 'return astralFly2TickAndReturn(thiz, true);', 1)
helper = '''static void* astralFly2TickAndReturn(LocalPlayer* player, bool gameReady) {
    if (gameReady && player) {
        astral_bypass_fly::MoveInputUpdate(player);
        astral_bypass_fly::LookTrackBegin(player);
        astral_bypass_fly::FlyOnNormalTick(player);
        astral_bypass_fly::LookTrackEnd(player, false);
        astral_bypass_fly::MoveInputRecord(player);
    } else { astral_bypass_fly::reset(); astral_gatyo_aura::reset(); }
    void* result = old_NormalTick(player);
    astral_fly2_adapter::tick(player, gameReady);
    return result;
}
'''
s = s[:normal_start] + helper + normal + s[normal_end:]

# Gatyo BypassFly observes input before serialization and restores packet bits
# after the game's original writer. The confirmed combat calls remain separate.
replace('\tif (panic) return old_PlayerAuthInputPacket(a1, a2);', '\tif (panic) return old_PlayerAuthInputPacket(a1, a2);\n    astral_bypass_fly::MoveInputOnAuthPacket(a1);')
replace('\treturn old_PlayerAuthInputPacket(a1, a2);', '    uint64_t flySavedBits[2];\n    astral_bypass_fly::FlyFilterAuthBits(a1, flySavedBits);\n    void* flyResult = old_PlayerAuthInputPacket(a1, a2);\n    astral_bypass_fly::FlyRestoreAuthBits(a1, flySavedBits);\n    return flyResult;')
replace('    if (panic) return old_Gravity(a1, a2, a3, a4, a5, a6);', '    if (panic) return old_Gravity(a1, a2, a3, a4, a5, a6);\n    astral_bypass_fly::MoveInputOnGravity((void*)a4);')

# Gatyo's local-facing writes happen after Astral's rotation logic, and the
# packet spoof runs after Astral's yaw spoof, just as the source prioritizes it.
replace('    return old_Intersects(thiz, a2, a3);', '    if (thiz == localPlayer) astral_gatyo_aura::applyLocal((LocalPlayer*)thiz);\n    if (thiz == localPlayer) astral_wihk_aura::applyLocal((LocalPlayer*)thiz);\n    return old_Intersects(thiz, a2, a3);')
replace('    uint64_t flySavedBits[2];', '    astral_gatyo_aura::applyPacket(a1);\n    astral_wihk_aura::applyPacket(a1);\n    uint64_t flySavedBits[2];')
replace('\tstd::vector<Mob*> actors = myLevel->getRuntimeActorList();', '\tstd::vector<Mob*> actors = myLevel->getRuntimeActorList();\n    astral_gatyo_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource);\n    astral_wihk_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource);')

# The ARM64 binary's placement entry uses x0-x2, w3, x4-x5 and w6.
# Upstream's six int arguments truncate pointers and drop w6; preserve the
# full registers. Argument semantics and safe synthetic invocation are NOT known.
replace('''int (*old_GameMode_FastBridge)(int a1, int a2, int *a3, int a4, int a5, int a6);
int GameMode_FastBridge(int a1, int a2, int *a3, int a4, int a5, int a6) {
\tif (panic) return old_GameMode_FastBridge(a1, a2, a3, a4, a5, a6);
\tif (fastBridge) {
\t\told_GameMode_FastBridge(a1, a2, a3, a4, a5, a6);
\t\treturn 0;
\t}
    return old_GameMode_FastBridge(a1, a2, a3, a4, a5, a6);
}''', '''astral::compat::PlacementFn old_GameMode_FastBridge;
std::uint64_t GameMode_FastBridge(std::uintptr_t a0, std::uintptr_t a1, std::uintptr_t a2,
                                  std::uint32_t a3, std::uintptr_t a4, std::uintptr_t a5, std::uint32_t a6) {
    const astral::compat::PlacementArgs args{a0,a1,a2,a3,a4,a5,a6};
    const auto result = astral::compat::forwardPlacement(old_GameMode_FastBridge, args);
    // Preserve the original adapter's FastBridge return policy.
    return (!panic && fastBridge) ? 0 : result;
}''')
replace('oxorany("§l§0[§5E-Client§0]§r Good Luck, Have Fun!")', 'oxorany("[Astral] Good luck and have fun!")')
start=s.index('JNIEXPORT jstring JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_getWindowRect(JNIEnv *env, jobject thiz) {')
end=s.index('\nvoid *(*old_Intersects)', start)
s=s[:start]+'''JNIEXPORT jstring JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_getWindowRect(JNIEnv *env, jobject) {
    char result[128];
    snprintf(result, sizeof(result), "%d|%d|%d|%d", astralX.load(), astralY.load(), astralW.load(), astralH.load());
    return env->NewStringUTF(result);
}
''' + s[end:]
replace('    g_Initialized=false;', '    g_Initialized=false;\n    astralW.store(0); astralH.store(0); g_window = nullptr;')
# Android recreates the overlay GL context on pause/resume: forget the adapter's GL object name caches so lazy paths re-create them.
replace('    if(!g_Initialized) {', '    if(!g_Initialized) {\n        // Android recreated the GL context: forget adapter GL object caches.\n        astral_gl_reset();')
# HUD extras: count every tick so the watermark can show an honest tick rate.
replace('\tCI = thiz;', '\tCI = thiz;\n    astral_hud_extras::noteTick();')
replace('''    DobbyHook(reinterpret_cast<void*>((const void*(*)(...))dlsym(handle, OBFUSCATE("Java_com_mojang_minecraftpe_MainActivity_nativeKeyHandler"))), reinterpret_cast<void*>(new_Java_com_mojang_minecraftpe_MainActivity_nativeKeyHandler), reinterpret_cast<void**>(&old_Java_com_mojang_minecraftpe_MainActivity_nativeKeyHandler));
\thexPatches.NativeKeyHandler = MemoryPatch::createWithHex(MineLib, Offsets64::NativeKeyHandler, "C0 03 5F D6");
\thexPatches.NativeKeyHandler.Modify();''', '''    // The stock key handler is intentionally untouched in the injected build.''')
replace('''        mineMap = KittyMemory::getLibraryMap(MineLib);
\t\thandle = dlopen(OBFUSCATE("libminecraftpe.so"), RTLD_LAZY);
    } while (!mineMap.isValid());''', '''        mineMap = KittyMemory::getLibraryMap(MineLib);
        if (!mineMap.isValid()) usleep(250000);
    } while (!mineMap.isValid());
    handle = dlopen(OBFUSCATE("libminecraftpe.so"), RTLD_LAZY);
    if (!handle || !astralValidateTarget()) {
        __android_log_print(ANDROID_LOG_ERROR, "Astral", "Target validation failed; no hooks installed");
        return nullptr;
    }''')
# Reuse the checked-in expected-byte list; never derive expected bytes from the running binary.
spec = importlib.util.spec_from_file_location('target', Path(__file__).with_name('check-astral-target.py'))
mod = importlib.util.module_from_spec(spec); spec.loader.exec_module(mod)
lines = []
for name, hexbytes in mod.EXPECTED.items():
    data = ','.join('0x'+hexbytes[i:i+2] for i in range(0,len(hexbytes),2))
    lines.append(f'    {{ const unsigned char expected[] = {{{data}}}; auto address = getAbsoluteAddress(MineLib, Offsets64::{name}); if (!address || memcmp((void*)address, expected, sizeof(expected))) return false; }}')
validate = 'static bool astralValidateTarget() {\n#if defined(__aarch64__)\n'+'\n'.join(lines)+'\n    return true;\n#else\n    return false;\n#endif\n}\n\n'
replace('void *hack_thread(void *) {', validate+'void *hack_thread(void *) {')
replace('    void* result = old_NormalTick(player);', '    if (gameReady) { astral_quick_commands::flush(); astral_chat::FlushSendQueue(); } else { astral_quick_commands::clearQueue(); astral_chat::ClearSendQueue(); astral_pop::PopCounterReset(); }\n    void* result = old_NormalTick(player);')
# NoRender rides ClientInstance::onTick: before the panic cut so the developer options are restored on panic/menu.
replace('    astral_hud_extras::noteTick();', '    astral_hud_extras::noteTick();\n\tastral_norender::NoRenderOnClientTick(thiz);')
replace('    void* result = old_NormalTick(player);', '    if (gameReady) astral_item_counter::tick(player);\n    void* result = old_NormalTick(player);')
# Include the combat modules and console in the default client. An explicit
# ASTRAL_COMBAT_LAB=0 remains available for isolated compatibility testing.
combat_lab = os.environ.get('ASTRAL_COMBAT_LAB', '1') != '0'
if combat_lab:
    replace('#include "gatyo_aura.h"', '#define ASTRAL_COMBAT_LAB 1\n#include "combat_lab.h"\n#include "gatyo_combat.h"\n#include "auto_use.h"\n#include "custom_sounds.h"\n#include "gatyo_fake.h"\n#include "gatyo_aura.h"\n#include "crystal_support.h"\n#include "crystal_common.h"\n#include "autocrystal.h"\n#include "autocrystalx.h"')
    replace('\tA64HookFunction((void *)getAbsoluteAddress(MineLib, Offsets64::NormalTick)', '\tastral_fake::install();\n\tA64HookFunction((void *)getAbsoluteAddress(MineLib, Offsets64::NormalTick)')
    replace('    void* result = old_NormalTick(player);', '    if (!gameReady) { astral_autouse::resetWorld(); astral_combat_lab::cancelIfArmed(); astral_gatyo::leaveWorld(); astral_fake::resetWorld(); astral_gatyo_aura::crystalSuiteReset(); }\n    void* result = old_NormalTick(player);')
    replace('    astral_gatyo_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource);', '    astral_fake::tick(thiz, myLevel, myBlockSource, playerPos, actors);\n    astral_autouse::tick(thiz, myGameMode, CI);\n    if (!astral_autouse::busy()) { astral_gatyo_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource); astral_wihk_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource); }\n    else if (astral_gatyo::cpvpActive()) astral_gatyo::cpvpTrack(0, {});\n    if (!astral_autouse::busy() && !astral_gatyo::cpvpActive()) astral_combat_lab::tick(thiz, myGameMode, playerPos, actors);\n    vec3_t astralFakeTarget;\n    bool astralHasFakeTarget = astral_fake::target(astralFakeTarget);\n    if (!astral_autouse::busy()) { astral_gatyo::tick(thiz, myLevel, myGameMode, myBlockSource, playerPos, CI, astralHasFakeTarget ? &astralFakeTarget : nullptr); astral_gatyo::cpvpTick(thiz, myGameMode, myBlockSource, playerPos, CI, actors); } else { astral_gatyo::tryTotem(thiz); }\n    if (!astral_gatyo::cpvpActive()) astral_gatyo_aura::AutoCrystalOnNormalTick(thiz, myLevel, myGameMode);\n    if (!astral_gatyo::cpvpActive()) astral_gatyo_aura::AutoCrystalXOnNormalTick(thiz, myLevel, myGameMode);')
    replace('if (mobAura) {', 'if (mobAura && !astral_gatyo::cpvpActive() && !astral_autouse::busy()) {')
    replace('if (killAura) {', 'if (killAura && !astral_gatyo::cpvpActive() && !astral_autouse::busy()) {')
    replace('    const auto result = astral::compat::forwardPlacement(old_GameMode_FastBridge, args);', '    const auto result = astral_combat_lab::placementExperiment(old_GameMode_FastBridge, args);\n    astral_gatyo_aura::AcNoteItemUse((void*)a1);  // a1 is the ItemStack of the touch; arms the eating window (AcEatingActive)\n    if (astral_autouse::traceUse.load()) astral_console::log.add("Use trace: useItemOn called (result %llu)", (unsigned long long)result);')
    replace('\tRenderHook();', '\tastral_combat_lab::install();\n\tastral_pop::InstallHooks();\n\tastral_custom_sounds::InstallHooks();\n\tastral_blockactor_guard::InstallHooks();\n\tRenderHook();')
else:
    # Isolated compatibility build: still ship Pop Sound + custom combat sounds.
    replace('\tRenderHook();', '\tastral_pop::InstallHooks();\n\tastral_custom_sounds::InstallHooks();\n\tRenderHook();')
# Feed NormalTick's entity list into the world-render scan (holes, all-ESP, pearls, log out spots).
tick_anchor = '\t\tif (!mobList.empty()) {'
if s.count(tick_anchor) != 1:
    raise ValueError('normal tick anchor not found')
s = s.replace(tick_anchor, '\t astral_world_render::onNormalTick(thiz, myBlockSource, actors, *playerPos);\n' + tick_anchor, 1)
# Drop the world-render scan state when leaving the world.
in_menu_anchor = '\trenderOresESP.clear();\n    return old_InMainMenu('
if s.count(in_menu_anchor) != 1:
    raise ValueError('InMainMenu anchor not found')
s = s.replace(in_menu_anchor, '\trenderOresESP.clear();\n    astral_world_render::worldRenderReset();\n    return old_InMainMenu(', 1)
p.write_text(s)
menu = jni / 'menu.h' 
m = menu.read_text()
def menu_replace(old, new, expected=1):
    global m
    if m.count(old) != expected:
        raise ValueError(f"unexpected menu source occurrence count: {m.count(old)} for {old[:80]!r}")
    m = m.replace(old, new)
m = m.replace('                        if (xrayDefault) RenderOreESP', '                        astral_preview::draw(draw_list, CameraPos, currentFov, currentViewMatrix);\n' + ('                        astral_fake::draw(draw_list, CameraPos, currentFov, currentViewMatrix);\n' if combat_lab else '') + '                        if (xrayDefault) RenderOreESP', 1)
# The classic tabbed window (and the intro pages before it) are replaced
# wholesale by the reimplemented ClickGUI: floating category windows, a top
# search bar and a reopen bubble. HUD elements keep drawing unchanged.
cg_start = m.index('\t ImGui::PushStyleVar(ImGuiStyleVar_WindowTitleAlign')
cg_end = m.index('\n\tif (CI != NULL) {', cg_start)
m = m[:cg_start] + '\t astral_panel::draw();\n\t}\n' + m[cg_end:]
# Array List HUD: right edge of the screen, HUD screen only.
arraylist_anchor = '\n    if (enableRainbow) {'
if m.count(arraylist_anchor) != 1:
    raise ValueError('array list HUD anchor not found')
m = m.replace(arraylist_anchor, '\n    astral_hud_extras::drawHud();\n    if (!inMenu && !panic) astral_arraylist::draw();\n    if (enableRainbow) {', 1)
m = m.replace('    astral_hud_extras::drawHud();\n', '    astral_hud_extras::drawHud();\n    astral_item_counter::draw();\n', 1)
# ESP health bar and gradient tracers live in menu_utils.h; world-space
# target marker and waypoints are queued with the ESP draw calls here.
m = m.replace('                        if (esp) RenderESP',
              '                        astral_hud_extras::drawWorldMarks(draw_list, CameraPos, currentFov, currentViewMatrix);\n                        astral_target_viz::draw(draw_list, CameraPos, currentFov, currentViewMatrix);\n' + ('                        astral_gatyo_aura::RenderAutoCrystal(draw_list, CameraPos, currentFov, currentViewMatrix);\n                        astral_gatyo_aura::RenderAutoCrystalX(draw_list, CameraPos, currentFov, currentViewMatrix);\n' if combat_lab else '') + '                        astral_world_render::draw(draw_list, CameraPos, currentFov, currentViewMatrix);\n                        astral_wihk_aura::drawRing(draw_list, CameraPos, currentFov, currentViewMatrix);\n                        if (esp) RenderESP', 1)
m = m.replace('\t          snprintf(textBuffer, sizeof(textBuffer), OBFUSCATE("Current position: %.2f, %.2f, %.2f"), playerPosX, playerPosY, playerPosZ);',
              '\t          if (astralCoordsDecimals) snprintf(textBuffer, sizeof(textBuffer), OBFUSCATE("Current position: %.2f, %.2f, %.2f"), playerPosX, playerPosY, playerPosZ); else snprintf(textBuffer, sizeof(textBuffer), OBFUSCATE("Current position: %.0f, %.0f, %.0f"), playerPosX, playerPosY, playerPosZ);', 1)
menu.write_text(m)
# menu_utils.h: shared HUD-extras toggles plus the two ESP render hooks.
mu = jni / 'menu_utils.h'
u = mu.read_text()
def mu_replace(old, new):
    global u
    if u.count(old) != 1:
        raise ValueError(f'unexpected menu_utils.h occurrence count: {u.count(old)} for {old[:80]!r}')
    u = u.replace(old, new, 1)
u = '#include "hud_extras.h"\n#include "world_render.h"\n' + u
# ESP: health/palette color overrides the outline color.
mu_replace('            else if (player.isProtected) {\n                currentColor = IM_COL32(255, 0, 0, 255);\n            }',
           '            else if (player.isProtected) {\n                currentColor = IM_COL32(255, 0, 0, 255);\n            }\n            else if (astralEspHealthColor) {\n                currentColor = ImGui::ColorConvertFloat4ToU32(astral_world_render::espHealthColor(player.health / 20.0f));\n            }\n            else if (astralEspPaletteColor) {\n                currentColor = ImGui::ColorConvertFloat4ToU32(astral_world_render::espPaletteColor());\n            }')
# ESP: skip players whose position pointer is unavailable before any dereference.
mu_replace('    for (PlayerStruct& player : nearPlayerList) {\n        if (!player.isBot) {',
           '    for (PlayerStruct& player : nearPlayerList) {\n        if (!player.position) continue;\n        if (!player.isBot) {')
# ESP: distance-scaled outline thickness (and box line thickness below).
mu_replace('            float correctedPosY = player.position->y - 1.62f;',
           '            float distanceFactor = astral_world_render::espDistanceFactor(cameraPos, player.position);\n            float correctedPosY = player.position->y - 1.62f;')
esp_start = u.index('            if (allVisible && espBox) {')
esp_end = u.index('\n            float verticalSpacing', esp_start)
esp_block = u[esp_start:esp_end].replace('outlineThickness', 'boxOutlineThickness')
esp_block = esp_block.replace('float boxThickness = 2.0f * scaleGlobal;', 'float boxThickness = 2.0f * scaleGlobal * distanceFactor;')
u = u[:esp_start] + '            float boxOutlineThickness = outlineThickness * distanceFactor;\n' + esp_block + u[esp_end:]
# ESP: totem pops next to the nametag.
mu_replace('                    std::vector<ColoredText> coloredText = convertMinecraftColorsToImGui(player.nameTag);\n\n                    float totalTextWidth = 0.0f;',
           '                    std::vector<ColoredText> coloredText = convertMinecraftColorsToImGui(player.nameTag);\n                    std::string popsText;\n                    if (astralEspPops) {\n                        int pops = astral_pop::popsOf(player.nickname);\n                        if (pops > 0) popsText = " " + std::to_string(pops) + " pops";\n                    }\n\n                    float totalTextWidth = 0.0f;')
mu_replace('                        totalTextWidth += width;\n                     }\n',
           '                        totalTextWidth += width;\n                     }\n                    if (!popsText.empty()) totalTextWidth += ImGui::CalcTextSize(popsText.c_str()).x;\n')
pops_anchor = '                         nameCurrentX += textSize.x;\n                     }\n                }'
pops_new = pops_anchor.replace('                     }', '                     }\n                     if (!popsText.empty()) {\n                         ImVec2 popsPos(nameCurrentX, nametagY);\n                         draw_list->AddText(nullptr, currentFontSize, ImVec2(popsPos.x - 1, popsPos.y - 1), outlineColor, popsText.c_str());\n                         draw_list->AddText(nullptr, currentFontSize, ImVec2(popsPos.x + 1, popsPos.y + 1), outlineColor, popsText.c_str());\n                         draw_list->AddText(nullptr, currentFontSize, ImVec2(popsPos.x - 1, popsPos.y + 1), outlineColor, popsText.c_str());\n                         draw_list->AddText(nullptr, currentFontSize, ImVec2(popsPos.x + 1, popsPos.y - 1), outlineColor, popsText.c_str());\n                         draw_list->AddText(nullptr, currentFontSize, popsPos, IM_COL32(255, 215, 0, 255), popsText.c_str());\n                     }', 1)
mu_replace(pops_anchor, pops_new)

mu_replace('                if (espPlatform) {',
           '                if (astralEspHealthBar) {\n                    astral_hud_extras::drawEspHealthBar(draw_list, screenTop, healthY, player.health);\n                }\n                if (espPlatform) {')
mu_replace('                    draw_list->AddLine(ImVec2(screenBottom.x, screenBottom.y), tracerEnd, currentColor, 2.0f * scaleGlobal);',
           '                    if (astralTracerGradient) {\n                        astral_hud_extras::gradientTracer(draw_list, ImVec2(screenBottom.x, screenBottom.y), tracerEnd, currentColor);\n                    } else {\n                        draw_list->AddLine(ImVec2(screenBottom.x, screenBottom.y), tracerEnd, currentColor, 2.0f * scaleGlobal);\n                    }')
mu.write_text(u)
mk = jni / 'Android.mk'
import shutil
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'menu' / 'module_menu.h', jni / 'module_menu.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'hud' / 'arraylist.h', jni / 'arraylist.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'hud' / 'hud_extras.h', jni / 'hud_extras.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'hud' / 'item_counter.h', jni / 'item_counter.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'hud' / 'world_render.h', jni / 'world_render.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'hud' / 'item_counter_icons.h', jni / 'item_counter_icons.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'hud' / 'target_viz.h', jni / 'target_viz.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'menu' / 'astral_config.h', jni / 'astral_config.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'menu' / 'astral_theme_gatyo.h', jni / 'astral_theme_gatyo.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'menu' / 'panel_gatyo.h', jni / 'panel_gatyo.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'menu' / 'setting_desc.h', jni / 'setting_desc.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'menu' / 'gl_reset.h', jni / 'gl_reset.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'menu' / 'astral_icons.h', jni / 'astral_icons.h')
if combat_lab:
    for file in ('combat_lab.h', 'live_console.h', 'gatyo_combat.h', 'gatyo_fake.h', 'fake_simulation.h', 'steve_skin.h', 'combat_modes.h', 'crystal_support.h', 'crystal_common.h', 'autocrystal.h', 'autocrystalx.h'):
        shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'combat-lab' / file, jni / file)
    path = jni / 'module_menu.h'
    menu_source = path.read_text()
    for old, new in (
        ('INFO, ', 'INFO, CRYSTAL_AURA, CRYSTAL_AURA_X, AUTO_TOTEM, FAKE_PLAYER, AUTO_USE, '),
        ('static Module combat[] = {{"Gatyo KillAura",', 'static Module combat[] = {{"Crystal Aura",nullptr,CRYSTAL_AURA},{"Crystal Aura X",nullptr,CRYSTAL_AURA_X},{"Auto Use",nullptr,AUTO_USE},{"Auto Totem",nullptr,AUTO_TOTEM},{"Fake player",nullptr,FAKE_PLAYER},{"Gatyo KillAura",'),
        ('    else if (m.settings == SCHEMATIC_PREVIEW)', '    else if (m.settings == CRYSTAL_AURA) astral_gatyo_aura::crystalUI();\n    else if (m.settings == CRYSTAL_AURA_X) astral_gatyo_aura::crystalXUI();\n    else if (m.settings == AUTO_USE) astral_autouse::ui();\n    else if (m.settings == AUTO_TOTEM) astral_gatyo::totemUI();\n    else if (m.settings == FAKE_PLAYER) astral_fake::ui();\n    else if (m.settings == SCHEMATIC_PREVIEW)'),
    ):
        if menu_source.count(old) != 1: raise ValueError('unexpected combat lab menu source')
        menu_source = menu_source.replace(old, new, 1)
    menu_source = menu_source.replace('*m.toggle = !active;', '*m.toggle = !active; astral_console::log.add("Module %s %s", m.name, *m.toggle ? "enabled" : "disabled");')
    path.write_text(menu_source)
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'compat' / 'placement_forward.h', jni / 'placement_forward.h')
for file in ('quick_commands.h', 'auto_use.h', 'use_state.h'):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'automation' / file, jni / file)
for file in ('preview_adapter.h', 'anchor.h', 'mcstructure.h', 'cube_mesh.h', 'cube_mesh.cpp', 'texture_catalog.h', 'texture_catalog.cpp'):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'schematic' / file, jni / file)
for file in ('fly2.h', 'fly2.cpp', 'fly2_adapter.h', 'fly2_limits.h', 'fly2_calculated.h', 'fly2_probe.h', 'gatyo_bypass_fly.h'):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'fly' / file, jni / file)
# Vendored decoders (dr_wav/dr_mp3/stb_vorbis) for the embedded combat-sound
# engine; copied verbatim into the jni tree so ndk-build can see them.
import shutil
import subprocess
tp_src = Path(__file__).resolve().parent.parent / 'astral-adapter' / 'third_party'
tp_dst = jni / 'third_party'
if tp_dst.exists():
    shutil.rmtree(tp_dst)
shutil.copytree(tp_src, tp_dst)
# Embedded combat sounds: bundle the 4 shipped clips as byte arrays. The
# generator wants numbered slots matching kSoundNames (1 = poof .. 4 = use_totem).
staging = jni / '_sounds_staging'
if staging.exists():
    shutil.rmtree(staging)
staging.mkdir()
for _slot, _src in zip(('1.ogg', '2.wav', '3.ogg', '4.ogg'), ('poof.ogg', 'lolz.wav', 'totem_pop.ogg', 'use_totem.ogg')):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'sounds' / _src, staging / _slot)
subprocess.run([sys.executable, str(Path(__file__).resolve().parent.parent / 'tools' / 'gen-embedded-sounds.py'),
                str(jni / 'EmbeddedSounds.h'), str(staging)], check=True)
shutil.rmtree(staging)
# The pinned E-Client archive ships Android.mk with `LOCAL_MODULE    := eclient_host`.
# Rewrite it so ndk-build emits libastral_host.so, which is the library name the
# smali loader, patch-minecraft-apk.sh and the CI lib checks all expect.
m = mk.read_text()
if 'LOCAL_MODULE    := eclient_host' not in m:
    raise ValueError('unexpected Android.mk LOCAL_MODULE (expected eclient_host from the pinned archive)')
m = m.replace('LOCAL_SRC_FILES := main.cpp \\', 'LOCAL_SRC_FILES := main.cpp \\\n    cube_mesh.cpp \\\n    texture_catalog.cpp \\\n    fly2.cpp \\\n    third_party/stb/stb_vorbis.c \\').replace('LOCAL_MODULE    := eclient_host', 'LOCAL_MODULE    := astral_host').replace('LOCAL_LDLIBS := -lz -landroid -lEGL -lGLESv2', 'LOCAL_LDLIBS := -lz -landroid -lEGL -lGLESv2 -laaudio', 1).replace('LOCAL_C_INCLUDES += $(LOCAL_PATH)/Includes', 'LOCAL_C_INCLUDES += $(LOCAL_PATH)/third_party/dr_libs\nLOCAL_C_INCLUDES += $(LOCAL_PATH)/third_party/stb\nLOCAL_C_INCLUDES += $(LOCAL_PATH)/Includes', 1).replace('include $(BUILD_SHARED_LIBRARY)', 'LOCAL_LDFLAGS += -Wl,-z,max-page-size=16384\ninclude $(BUILD_SHARED_LIBRARY)')
mk.write_text(m)

# variables.h: declare the Gatyo world-render globals (before saveConfig, so the
# config writer and the load path below can persist them) and persist them in
# the Astral JSON config. New modules keep their state across restarts like
# every other Astral toggle.
vg = jni / 'variables.h'
v = vg.read_text()
if 'astral_adapter_gatyo_visuals' not in v:
    globals_block = '''
// ---- astral_adapter_gatyo_visuals: Gatyo visual modules ----
bool astralScreenTint = false;
float astralScreenTintColor[4] = {140 / 255.0f, 60 / 255.0f, 230 / 255.0f, 0.12f};
bool astralChunkBorders = false;
bool astralCustomText = false;
std::string astralCustomTextValue = "Astral";
float astralCustomTextSize = 1.0f;
bool astralHudImage = false;
float astralHudImageScale = 1.0f, astralHudImageOpacity = 1.0f;
bool astralPearlTracker = false, astralPearlPredict = true, astralPearlOwner = true;
float astralPearlColor[3] = {120 / 255.0f, 220 / 255.0f, 200 / 255.0f};
bool astralLogSpot = false, astralLogSpotNotify = true;
int astralLogSpotMinutes = 5;
float astralLogSpotColor[3] = {255 / 255.0f, 70 / 255.0f, 90 / 255.0f};
bool astralDmgIndicators = false;
float astralDmgSize = 1.0f, astralDmgDuration = 1.2f;
int astralDmgColorMode = 0;  // 0 classic, 1 palette, 2 custom
float astralDmgColor[3] = {249 / 255.0f, 168 / 255.0f, 212 / 255.0f};
bool astralEspPops = true, astralEspHealthColor = false, astralEspPaletteColor = false, astralEspDistanceScale = false;
bool astralHoleEsp = false, astralHoleEspFill = true, astralHoleEspOutline = true;
int astralHoleEspRadiusH = 7, astralHoleEspRadiusV = 6, astralHoleEspDistance = 30;
float astralHoleEspHeight = 0.75f, astralHoleEspOpacity = 0.35f;
float astralHoleBedrockColor[3] = {0.0f, 1.0f, 0.0f};
float astralHoleObsidianColor[3] = {1.0f, 0.0f, 0.0f};
float astralHoleMixedColor[3] = {1.0f, 1.0f, 0.0f};
bool astralAllEsp = false, astralAllEspPlayers = false, astralAllEspMobs = false, astralAllEspItems = false, astralAllEspXp = false;
bool astralAllEspCrystals = false, astralAllEspTnt = false, astralAllEspBoats = false, astralAllEspMinecarts = false;
int astralAllEspMode = 0;  // 0 box + tracer, 1 tracer only, 2 box only
int astralAllEspRadius = 48, astralAllEspYRange = 32, astralAllEspBudget = 8192, astralAllEspMaxBoxes = 400;
float astralAllEspOpacity = 0.2f;
std::string astralAllEspCustom;
std::vector<std::string> astralAllEspSelected = {"chest", "trapped_chest", "ender_chest", "shulker_box", "barrel"};
bool astralUiTooltips = true;
bool astralUiBgImage = false;
float astralUiBgImageOpacity = 0.5f;
// ---- end astral_adapter_gatyo_visuals ----
'''
    save_block = '\tcfg["astralScreenTint"] = astralScreenTint;\n'
    save_block += '\tcfg["astralScreenTintColor"] = json::array({astralScreenTintColor[0], astralScreenTintColor[1], astralScreenTintColor[2], astralScreenTintColor[3]});\n'
    save_block += '\tcfg["astralChunkBorders"] = astralChunkBorders;\n'
    save_block += '\tcfg["astralCustomText"] = astralCustomText;\n'
    save_block += '\tcfg["astralCustomTextValue"] = astralCustomTextValue;\n'
    save_block += '\tcfg["astralCustomTextSize"] = astralCustomTextSize;\n'
    save_block += '\tcfg["astralHudImage"] = astralHudImage;\n'
    save_block += '\tcfg["astralHudImageScale"] = astralHudImageScale;\n'
    save_block += '\tcfg["astralHudImageOpacity"] = astralHudImageOpacity;\n'
    save_block += '\tcfg["astralPearlTracker"] = astralPearlTracker;\n'
    save_block += '\tcfg["astralPearlPredict"] = astralPearlPredict;\n'
    save_block += '\tcfg["astralPearlOwner"] = astralPearlOwner;\n'
    save_block += '\tcfg["astralPearlColor"] = json::array({astralPearlColor[0], astralPearlColor[1], astralPearlColor[2]});\n'
    save_block += '\tcfg["astralLogSpot"] = astralLogSpot;\n'
    save_block += '\tcfg["astralLogSpotNotify"] = astralLogSpotNotify;\n'
    save_block += '\tcfg["astralLogSpotMinutes"] = astralLogSpotMinutes;\n'
    save_block += '\tcfg["astralLogSpotColor"] = json::array({astralLogSpotColor[0], astralLogSpotColor[1], astralLogSpotColor[2]});\n'
    save_block += '\tcfg["astralDmgIndicators"] = astralDmgIndicators;\n'
    save_block += '\tcfg["astralDmgSize"] = astralDmgSize;\n'
    save_block += '\tcfg["astralDmgDuration"] = astralDmgDuration;\n'
    save_block += '\tcfg["astralDmgColorMode"] = astralDmgColorMode;\n'
    save_block += '\tcfg["astralDmgColor"] = json::array({astralDmgColor[0], astralDmgColor[1], astralDmgColor[2]});\n'
    save_block += '\tcfg["astralEspPops"] = astralEspPops;\n'
    save_block += '\tcfg["astralEspHealthColor"] = astralEspHealthColor;\n'
    save_block += '\tcfg["astralEspPaletteColor"] = astralEspPaletteColor;\n'
    save_block += '\tcfg["astralEspDistanceScale"] = astralEspDistanceScale;\n'
    save_block += '\tcfg["astralHoleEsp"] = astralHoleEsp;\n'
    save_block += '\tcfg["astralHoleEspFill"] = astralHoleEspFill;\n'
    save_block += '\tcfg["astralHoleEspOutline"] = astralHoleEspOutline;\n'
    save_block += '\tcfg["astralHoleEspRadiusH"] = astralHoleEspRadiusH;\n'
    save_block += '\tcfg["astralHoleEspRadiusV"] = astralHoleEspRadiusV;\n'
    save_block += '\tcfg["astralHoleEspDistance"] = astralHoleEspDistance;\n'
    save_block += '\tcfg["astralHoleEspHeight"] = astralHoleEspHeight;\n'
    save_block += '\tcfg["astralHoleEspOpacity"] = astralHoleEspOpacity;\n'
    save_block += '\tcfg["astralHoleBedrockColor"] = json::array({astralHoleBedrockColor[0], astralHoleBedrockColor[1], astralHoleBedrockColor[2]});\n'
    save_block += '\tcfg["astralHoleObsidianColor"] = json::array({astralHoleObsidianColor[0], astralHoleObsidianColor[1], astralHoleObsidianColor[2]});\n'
    save_block += '\tcfg["astralHoleMixedColor"] = json::array({astralHoleMixedColor[0], astralHoleMixedColor[1], astralHoleMixedColor[2]});\n'
    save_block += '\tcfg["astralAllEsp"] = astralAllEsp;\n'
    save_block += '\tcfg["astralAllEspMode"] = astralAllEspMode;\n'
    save_block += '\tcfg["astralAllEspRadius"] = astralAllEspRadius;\n'
    save_block += '\tcfg["astralAllEspYRange"] = astralAllEspYRange;\n'
    save_block += '\tcfg["astralAllEspBudget"] = astralAllEspBudget;\n'
    save_block += '\tcfg["astralAllEspMaxBoxes"] = astralAllEspMaxBoxes;\n'
    save_block += '\tcfg["astralAllEspOpacity"] = astralAllEspOpacity;\n'
    save_block += '\tcfg["astralAllEspCustom"] = astralAllEspCustom;\n'
    save_block += '\tcfg["astralAllEspSelected"] = astralAllEspSelected;\n'
    save_block += '\tcfg["astralAllEspPlayers"] = astralAllEspPlayers;\n'
    save_block += '\tcfg["astralAllEspMobs"] = astralAllEspMobs;\n'
    save_block += '\tcfg["astralAllEspItems"] = astralAllEspItems;\n'
    save_block += '\tcfg["astralAllEspXp"] = astralAllEspXp;\n'
    save_block += '\tcfg["astralAllEspCrystals"] = astralAllEspCrystals;\n'
    save_block += '\tcfg["astralAllEspTnt"] = astralAllEspTnt;\n'
    save_block += '\tcfg["astralAllEspBoats"] = astralAllEspBoats;\n'
    save_block += '\tcfg["astralAllEspMinecarts"] = astralAllEspMinecarts;\n'
    save_block += '\tcfg["astralUiTooltips"] = astralUiTooltips;\n'
    save_block += '\tcfg["astralUiBgImage"] = astralUiBgImage;\n'
    save_block += '\tcfg["astralUiBgImageOpacity"] = astralUiBgImageOpacity;\n'
    save_anchor = '\tcfg["esp"] = esp;\n'
    if v.count(save_anchor) != 1:
        raise ValueError('variables save anchor not found')
    v = v.replace(save_anchor, save_anchor + save_block, 1)
    load_block = '\tastralScreenTint = cfg.value("astralScreenTint", astralScreenTint);\n'
    load_block += '\tif (cfg.contains("astralScreenTintColor") && cfg["astralScreenTintColor"].is_array()) { for (int i = 0; i < 4 && i < (int)cfg["astralScreenTintColor"].size(); i++) astralScreenTintColor[i] = cfg["astralScreenTintColor"][i].get<float>(); }\n'
    load_block += '\tastralChunkBorders = cfg.value("astralChunkBorders", astralChunkBorders);\n'
    load_block += '\tastralCustomText = cfg.value("astralCustomText", astralCustomText);\n'
    load_block += '\tastralCustomTextValue = cfg.value("astralCustomTextValue", astralCustomTextValue);\n'
    load_block += '\tastralCustomTextSize = cfg.value("astralCustomTextSize", astralCustomTextSize);\n'
    load_block += '\tastralHudImage = cfg.value("astralHudImage", astralHudImage);\n'
    load_block += '\tastralHudImageScale = cfg.value("astralHudImageScale", astralHudImageScale);\n'
    load_block += '\tastralHudImageOpacity = cfg.value("astralHudImageOpacity", astralHudImageOpacity);\n'
    load_block += '\tastralPearlTracker = cfg.value("astralPearlTracker", astralPearlTracker);\n'
    load_block += '\tastralPearlPredict = cfg.value("astralPearlPredict", astralPearlPredict);\n'
    load_block += '\tastralPearlOwner = cfg.value("astralPearlOwner", astralPearlOwner);\n'
    load_block += '\tif (cfg.contains("astralPearlColor") && cfg["astralPearlColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["astralPearlColor"].size(); i++) astralPearlColor[i] = cfg["astralPearlColor"][i].get<float>(); }\n'
    load_block += '\tastralLogSpot = cfg.value("astralLogSpot", astralLogSpot);\n'
    load_block += '\tastralLogSpotNotify = cfg.value("astralLogSpotNotify", astralLogSpotNotify);\n'
    load_block += '\tastralLogSpotMinutes = cfg.value("astralLogSpotMinutes", astralLogSpotMinutes);\n'
    load_block += '\tif (cfg.contains("astralLogSpotColor") && cfg["astralLogSpotColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["astralLogSpotColor"].size(); i++) astralLogSpotColor[i] = cfg["astralLogSpotColor"][i].get<float>(); }\n'
    load_block += '\tastralDmgIndicators = cfg.value("astralDmgIndicators", astralDmgIndicators);\n'
    load_block += '\tastralDmgSize = cfg.value("astralDmgSize", astralDmgSize);\n'
    load_block += '\tastralDmgDuration = cfg.value("astralDmgDuration", astralDmgDuration);\n'
    load_block += '\tastralDmgColorMode = cfg.value("astralDmgColorMode", astralDmgColorMode);\n'
    load_block += '\tif (cfg.contains("astralDmgColor") && cfg["astralDmgColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["astralDmgColor"].size(); i++) astralDmgColor[i] = cfg["astralDmgColor"][i].get<float>(); }\n'
    load_block += '\tastralEspPops = cfg.value("astralEspPops", astralEspPops);\n'
    load_block += '\tastralEspHealthColor = cfg.value("astralEspHealthColor", astralEspHealthColor);\n'
    load_block += '\tastralEspPaletteColor = cfg.value("astralEspPaletteColor", astralEspPaletteColor);\n'
    load_block += '\tastralEspDistanceScale = cfg.value("astralEspDistanceScale", astralEspDistanceScale);\n'
    load_block += '\tastralHoleEsp = cfg.value("astralHoleEsp", astralHoleEsp);\n'
    load_block += '\tastralHoleEspFill = cfg.value("astralHoleEspFill", astralHoleEspFill);\n'
    load_block += '\tastralHoleEspOutline = cfg.value("astralHoleEspOutline", astralHoleEspOutline);\n'
    load_block += '\tastralHoleEspRadiusH = cfg.value("astralHoleEspRadiusH", astralHoleEspRadiusH);\n'
    load_block += '\tastralHoleEspRadiusV = cfg.value("astralHoleEspRadiusV", astralHoleEspRadiusV);\n'
    load_block += '\tastralHoleEspDistance = cfg.value("astralHoleEspDistance", astralHoleEspDistance);\n'
    load_block += '\tastralHoleEspHeight = cfg.value("astralHoleEspHeight", astralHoleEspHeight);\n'
    load_block += '\tastralHoleEspOpacity = cfg.value("astralHoleEspOpacity", astralHoleEspOpacity);\n'
    load_block += '\tif (cfg.contains("astralHoleBedrockColor") && cfg["astralHoleBedrockColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["astralHoleBedrockColor"].size(); i++) astralHoleBedrockColor[i] = cfg["astralHoleBedrockColor"][i].get<float>(); }\n'
    load_block += '\tif (cfg.contains("astralHoleObsidianColor") && cfg["astralHoleObsidianColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["astralHoleObsidianColor"].size(); i++) astralHoleObsidianColor[i] = cfg["astralHoleObsidianColor"][i].get<float>(); }\n'
    load_block += '\tif (cfg.contains("astralHoleMixedColor") && cfg["astralHoleMixedColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["astralHoleMixedColor"].size(); i++) astralHoleMixedColor[i] = cfg["astralHoleMixedColor"][i].get<float>(); }\n'
    load_block += '\tastralAllEsp = cfg.value("astralAllEsp", astralAllEsp);\n'
    load_block += '\tastralAllEspMode = cfg.value("astralAllEspMode", astralAllEspMode);\n'
    load_block += '\tastralAllEspRadius = cfg.value("astralAllEspRadius", astralAllEspRadius);\n'
    load_block += '\tastralAllEspYRange = cfg.value("astralAllEspYRange", astralAllEspYRange);\n'
    load_block += '\tastralAllEspBudget = cfg.value("astralAllEspBudget", astralAllEspBudget);\n'
    load_block += '\tastralAllEspMaxBoxes = cfg.value("astralAllEspMaxBoxes", astralAllEspMaxBoxes);\n'
    load_block += '\tastralAllEspOpacity = cfg.value("astralAllEspOpacity", astralAllEspOpacity);\n'
    load_block += '\tastralAllEspCustom = cfg.value("astralAllEspCustom", astralAllEspCustom);\n'
    load_block += '\tif (cfg.contains("astralAllEspSelected") && cfg["astralAllEspSelected"].is_array()) {\n'
    load_block += '\t\tastralAllEspSelected.clear();\n'
    load_block += '\t\tfor (const auto& entry : cfg["astralAllEspSelected"]) { if (entry.is_string()) astralAllEspSelected.push_back(entry.get<std::string>()); }\n'
    load_block += '\t}\n'
    load_block += '\tastralAllEspPlayers = cfg.value("astralAllEspPlayers", astralAllEspPlayers);\n'
    load_block += '\tastralAllEspMobs = cfg.value("astralAllEspMobs", astralAllEspMobs);\n'
    load_block += '\tastralAllEspItems = cfg.value("astralAllEspItems", astralAllEspItems);\n'
    load_block += '\tastralAllEspXp = cfg.value("astralAllEspXp", astralAllEspXp);\n'
    load_block += '\tastralAllEspCrystals = cfg.value("astralAllEspCrystals", astralAllEspCrystals);\n'
    load_block += '\tastralAllEspTnt = cfg.value("astralAllEspTnt", astralAllEspTnt);\n'
    load_block += '\tastralAllEspBoats = cfg.value("astralAllEspBoats", astralAllEspBoats);\n'
    load_block += '\tastralAllEspMinecarts = cfg.value("astralAllEspMinecarts", astralAllEspMinecarts);\n'
    load_block += '\tastralUiTooltips = cfg.value("astralUiTooltips", astralUiTooltips);\n'
    load_block += '\tastralUiBgImage = cfg.value("astralUiBgImage", astralUiBgImage);\n'
    load_block += '\tastralUiBgImageOpacity = cfg.value("astralUiBgImageOpacity", astralUiBgImageOpacity);\n'
    load_anchor = '\tesp = cfg.value("esp", esp);\n'
    if v.count(load_anchor) != 1:
        raise ValueError('variables load anchor not found')
    v = v.replace(load_anchor, load_anchor + load_block, 1)
    save_anchor2 = 'void saveConfig(std::string path) {'
    if v.count(save_anchor2) != 1:
        raise ValueError('saveConfig anchor not found')
    v = v.replace(save_anchor2, globals_block + '\n' + save_anchor2, 1)
    vg.write_text(v)

# autoCrystal/autoCrystalX suite (ported from the Nibiru client): globals with
# the same defaults, persisted in the Astral JSON config like every other
# module. Keys are the source names so the suite stays recognizable.
crystal_keys = [
    # name, type, default, clamp lo, clamp hi (None = no clamp)
    ('autoCrystal', 'bool', 'false', None, None),
    ('acPriority', 'int', '0', 0, 1), ('acWhileEating', 'bool', 'true', None, None),
    ('acBreak', 'bool', 'true', None, None), ('acInhibit', 'bool', 'true', None, None),
    ('acBreakDelay', 'int', '0', 0, 20), ('acBreakRange', 'float', '4.5f', '0.5f', '12.0f'),
    ('acMultitask', 'bool', 'false', None, None), ('acBuildSpeed', 'int', '1', 1, 3),
    ('acPlace', 'bool', 'true', None, None), ('acPlaceDelay', 'int', '0', 0, 20),
    ('acPlaceRange', 'float', '4.5f', '0.5f', '12.0f'),
    ('acPacketPlace', 'bool', 'false', None, None), ('acPacketAttack', 'bool', 'false', None, None),
    ('acProximity', 'float', '0.0f', '0.0f', '12.0f'), ('acEnemyDamage', 'float', '3.0f', '0.0f', '20.0f'),
    ('acSelfDamage', 'float', '8.0f', '0.0f', '20.0f'), ('acSwitch', 'int', '2', 0, 3),
    ('acAlternate', 'bool', 'false', None, None), ('acMultiPlace', 'int', '1', 1, 5),
    ('acIDPredict', 'bool', 'false', None, None), ('acIDDelay', 'int', '0', 0, 20),
    ('acKASync', 'bool', 'false', None, None), ('acPostDelay', 'int', '4', 0, 20),
    ('acRotate', 'bool', 'true', None, None), ('acSelf', 'bool', 'false', None, None),
    ('acRender', 'bool', 'true', None, None), ('acDamageText', 'bool', 'true', None, None),
    ('acFade', 'bool', 'true', None, None), ('acFlat', 'bool', 'false', None, None),
    ('acSlide', 'bool', 'true', None, None), ('acSlideSpeed', 'float', '3.0f', '1.0f', '8.0f'),
    ('acFadeDuration', 'int', '8', 1, 40),
    ('acFillColor', 'color4', '{1.0f, 0.82f, 0.45f, 0.28f}', None, None),
    ('acLineColor', 'color4', '{1.0f, 0.78f, 0.40f, 0.75f}', None, None),
    ('acTextColor', 'color4', '{1.0f, 0.45f, 0.45f, 1.0f}', None, None),
    ('autoCrystalX', 'bool', 'false', None, None),
    ('acxPlace', 'bool', 'true', None, None), ('acxPacketPlace', 'bool', 'false', None, None),
    ('acxBreak', 'bool', 'true', None, None),
    ('acxPlaceDelay', 'int', '0', 0, 20), ('acxBreakDelay', 'int', '0', 0, 20),
    ('acxEatStop', 'bool', 'true', None, None),
    ('acxSync', 'bool', 'false', None, None), ('acxSyncDelay', 'int', '4', 0, 20),
    ('acxTargetRange', 'float', '12.0f', '1.0f', '48.0f'),
    ('acxPlaceRange', 'float', '4.5f', '0.5f', '12.0f'), ('acxBreakRange', 'float', '4.5f', '0.5f', '12.0f'),
    ('acxProximity', 'float', '13.0f', '0.0f', '48.0f'), ('acxEnemyDamage', 'float', '3.0f', '0.0f', '20.0f'),
    ('acxSelfDamage', 'float', '20.0f', '0.0f', '20.0f'), ('acxMinDamage', 'float', '3.0f', '0.0f', '20.0f'),
    ('acxPriority', 'int', '0', 0, 1),
    ('acxPhase', 'bool', 'false', None, None), ('acxMultitask', 'bool', 'false', None, None),
    ('acxJava', 'bool', 'false', None, None), ('acxRotate', 'bool', 'true', None, None),
    ('acxTerrain', 'bool', 'false', None, None), ('acxPacketTerrain', 'bool', 'false', None, None),
    ('acxAirPlace', 'bool', 'false', None, None),
    ('acxBlocksPerTick', 'int', '1', 1, 4), ('acxTerrainProx', 'float', '4.5f', '0.5f', '10.0f'),
    ('acxTerrainDelay', 'int', '2', 0, 10), ('acxSwitch', 'int', '2', 0, 3),
    ('acxAlternate', 'bool', 'false', None, None), ('acxPlaceCount', 'int', '2', 1, 6),
    ('acxSpread', 'bool', 'false', None, None), ('acxWasteAmount', 'float', '0.0f', '0.0f', '10.0f'),
    ('acxSelf', 'bool', 'false', None, None),
    ('acxIDPredict', 'bool', 'false', None, None), ('acxIDDelay', 'int', '0', 0, 20),
    ('acxIDPackets', 'int', '4', 1, 20), ('acxIDDamage', 'float', '4.0f', '0.0f', '20.0f'),
    ('acxDynamic', 'bool', 'false', None, None), ('acxPredictTicks', 'int', '0', 0, 10),
    ('acxVelWeight', 'float', '0.5f', '0.01f', '1.0f'), ('acxIntercept', 'float', '1.0f', '0.0f', '2.0f'),
    ('acxRender', 'bool', 'true', None, None), ('acxDamageText', 'bool', 'true', None, None),
    ('acxFade', 'bool', 'true', None, None), ('acxFlat', 'bool', 'false', None, None),
    ('acxLerp', 'bool', 'true', None, None), ('acxSpeed', 'float', '12.0f', '1.0f', '30.0f'),
    ('acxFadeDuration', 'int', '8', 1, 40),
    ('acxFillColor', 'color4', '{1.0f, 0.82f, 0.45f, 0.28f}', None, None),
    ('acxLineColor', 'color4', '{1.0f, 0.78f, 0.40f, 0.75f}', None, None),
    ('acxTextColor', 'color4', '{1.0f, 0.45f, 0.45f, 1.0f}', None, None),
]
crystal_globals = '\n// ---- astral_adapter_crystal: AutoCrystal suite (Nibiru port) ----\n'
for name, typ, default, lo, hi in crystal_keys:
    if typ == 'color4':
        crystal_globals += f'float {name}[4] = {default};\n'
    else:
        crystal_globals += f'{typ} {name} = {default};\n'
crystal_globals += '// ---- end astral_adapter_crystal ----\n'
crystal_save = ''
for name, typ, default, lo, hi in crystal_keys:
    if typ == 'color4':
        crystal_save += f'\tcfg["{name}"] = json::array({{{name}[0], {name}[1], {name}[2], {name}[3]}});\n'
    else:
        crystal_save += f'\tcfg["{name}"] = {name};\n'
crystal_load = ''
for name, typ, default, lo, hi in crystal_keys:
    if typ == 'color4':
        crystal_load += (f'\tif (cfg.contains("{name}") && cfg["{name}"].is_array() && cfg["{name}"].size() == 4) {{\n'
                         f'\t\tfor (int i = 0; i < 4; i++) {{\n'
                         f'\t\t\tif (cfg["{name}"][i].is_number()) {name}[i] = ImClamp(cfg["{name}"][i].get<float>(), 0.0f, 1.0f);\n'
                         f'\t\t}}\n\t}}\n')
    elif lo is not None:
        crystal_load += f'\t{name} = ImClamp(cfg.value("{name}", {name}), {lo}, {hi});\n'
    else:
        crystal_load += f'\t{name} = cfg.value("{name}", {name});\n'
vg = jni / 'variables.h'
v = vg.read_text()
# astral_adapter_popsound: Pop Sound module globals + config persistence.
if 'astral_adapter_popsound' not in v:
    # popSoundTotem / popSoundHit: 0 = None, 1..4 = pool order
    # (1 poof, 2 lolz, 3 totem_pop, 4 use_totem). Legacy popSoundVariant (0/1)
    # is migrated once on load: popSoundTotem = popSound ? variant + 1 : 0.
    popsound_globals = '\n// ---- astral_adapter_popsound ----\nbool popSound = true;\nint popSoundTotem = 1;\nint popSoundCrystals = 0;\nint popSoundHit = 0;\nint popSoundKill = 0;\n// ---- end astral_adapter_popsound ----\n'
    popsound_anchor = 'void saveConfig(std::string path) {'
    if v.count(popsound_anchor) != 1:
        raise ValueError('popsound saveConfig anchor not found')
    v = v.replace(popsound_anchor, popsound_globals + '\n' + popsound_anchor, 1)
    popsound_save = '\tcfg["popSound"] = popSound;\n\tcfg["popSoundTotem"] = popSoundTotem;\n\tcfg["popSoundCrystals"] = popSoundCrystals;\n\tcfg["popSoundHit"] = popSoundHit;\n\tcfg["popSoundKill"] = popSoundKill;\n'
    psound_save_anchor = '\tcfg["esp"] = esp;\n'
    if v.count(psound_save_anchor) != 1:
        raise ValueError('popsound save anchor not found')
    v = v.replace(psound_save_anchor, psound_save_anchor + popsound_save, 1)
    popsound_load = ('\tpopSound = cfg.value("popSound", popSound);\n'
                     '\tif (cfg.contains("popSoundTotem")) {\n'
                     '\t\tpopSoundTotem = ImClamp(cfg.value("popSoundTotem", popSoundTotem), 0, 4);\n'
                     '\t} else if (cfg.contains("popSoundVariant")) {\n'
                     '\t\tpopSoundTotem = popSound ? ImClamp(cfg.value("popSoundVariant", 0) + 1, 0, 4) : 0;\n'
                     '\t}\n'
                     '\tpopSoundHit = ImClamp(cfg.value("popSoundHit", popSoundHit), 0, 4);\n'
                     '\tpopSoundCrystals = ImClamp(cfg.value("popSoundCrystals", popSoundCrystals), 0, 4);\n'
                     '\tpopSoundKill = ImClamp(cfg.value("popSoundKill", popSoundKill), 0, 4);\n')
    psound_load_anchor = '\tesp = cfg.value("esp", esp);\n'
    if v.count(psound_load_anchor) != 1:
        raise ValueError('popsound load anchor not found')
    v = v.replace(psound_load_anchor, psound_load_anchor + popsound_load, 1)
    vg.write_text(v)

if 'astral_adapter_crystal' not in v:
    save_anchor = '\tcfg["esp"] = esp;\n'
    if v.count(save_anchor) != 1:
        raise ValueError('crystal save anchor not found')
    v = v.replace(save_anchor, save_anchor + crystal_save, 1)
    load_anchor = '\tesp = cfg.value("esp", esp);\n'
    if v.count(load_anchor) != 1:
        raise ValueError('crystal load anchor not found')
    v = v.replace(load_anchor, load_anchor + crystal_load, 1)
    save_anchor2 = 'void saveConfig(std::string path) {'
    if v.count(save_anchor2) != 1:
        raise ValueError('crystal saveConfig anchor not found')
    v = v.replace(save_anchor2, crystal_globals + '\n' + save_anchor2, 1)
    vg.write_text(v)

for file in ('gatyo_aura.h', 'gatyo_rotation.h', 'flora_gatyo.h'):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'gatyo-aura' / file, jni / file)
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'wihk-aura' / 'wihk_aura.h', jni / 'wihk_aura.h')
for file in ('gatyo_chat.h', 'gatyo_pop.h', 'gatyo_norender.h'):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'gatyo-modules' / file, jni / file)
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'audio' / 'custom_sounds.h', jni / 'custom_sounds.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'astral-adapter' / 'blockactor-guard' / 'blockactor_crash_guard.h', jni / 'blockactor_crash_guard.h')
