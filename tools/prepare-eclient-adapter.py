#!/usr/bin/env python3
"""Apply the minimal in-process adapter to a temporary copy of E-Client."""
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
offsets_path = jni / 'offsets.h'
offsets_text = offsets_path.read_text()
old_unlock = 'UnlockMarket = 0x76CF620'
if offsets_text.count(old_unlock) != 1:
    raise ValueError('expected one upstream UnlockMarket entry')
offsets_path.write_text(offsets_text.replace(old_unlock, 'UnlockMarket = 0x76CF618', 1))
# Keep an unscaled style for each new ImGui context. The upstream static
# isLoaded flag outlives destroyed contexts and causes tiny controls after a
# remount; scale afresh on every valid resize without compounding the scale.
replace('\tembraceTheDarkness();', '\tembraceTheDarkness();\n    astralConfigInit();\n    eclientBaseStyle = ImGui::GetStyle();\n    eclientAppliedGuiScale = -1.0f;')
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
        style = eclientBaseStyle;
        scaleGlobal = calculateResolutionScale(screenWidth, screenHeight, 2480, 1116);
        calcResX = calculateResolutionX(screenWidth, 2480);
        style.ScaleAllSizes(scaleGlobal * 3.5f * eclientGuiScale);
        io.FontGlobalScale = scaleGlobal * eclientGuiScale;
        eclientAppliedGuiScale = eclientGuiScale;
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
static ImGuiStyle eclientBaseStyle;
static float eclientGuiScale = 1.0f, eclientAppliedGuiScale = -1.0f;
static std::atomic<int> eclientX{0}, eclientY{0}, eclientW{0}, eclientH{0};''')
replace('        removeDirectory(oxorany("/data/data/") + GameName + oxorany("/app_lib"));\n        saveConfig(oxorany("/data/data/") + GameName + oxorany("/xal/config.json"));', '''        static auto lastSave = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        if (now - lastSave >= std::chrono::seconds(5)) {
            std::error_code dirError;
            fs::create_directories(oxorany("/data/data/") + GameName + oxorany("/xal"), dirError);
            saveConfig(oxorany("/data/data/") + GameName + oxorany("/xal/config.json"));
            lastSave = now;
        }''')
# Scale is applied from an unscaled base style, before starting the next frame.
replace('        ImGui_ImplOpenGL3_NewFrame();', """        if (screenWidth > 0 && screenHeight > 0 && eclientAppliedGuiScale != eclientGuiScale) {
            ImGuiStyle& style = ImGui::GetStyle();
            style = eclientBaseStyle;
            style.ScaleAllSizes(scaleGlobal * 3.5f * eclientGuiScale);
            io.FontGlobalScale = scaleGlobal * eclientGuiScale;
            style.ScrollbarSize = std::max(style.ScrollbarSize, 18.0f);
            style.GrabMinSize = std::max(style.GrabMinSize, 18.0f);
            eclientAppliedGuiScale = eclientGuiScale;
        }
        ImGui_ImplOpenGL3_NewFrame();""")
replace('        BeginDraw();', '''        BeginDraw();
        eclient_module_menu::drawShortcuts();
        {
            int bx = 0, by = 0, bw = 0, bh = 0;
            eclient_panel::bounds(bx, by, bw, bh);
            eclientX.store(bx); eclientY.store(by); eclientW.store(bw); eclientH.store(bh);
        }''')
# Queue touch transitions on the GL thread for ImGui's event processing: directly
# changing MouseDown can collapse a fast DOWN+UP into a single invisible tap.
replace("\tio.MousePos = ImVec2(PosX, PosY);\n\tio.MouseDown[0] = down;", "\tio.AddMousePosEvent(PosX, PosY);\n\tio.AddMouseButtonEvent(0, down);")
replace('#include "menu_utils.h"', '#include "menu_utils.h"\n#include "fly2_adapter.h"\n#include "gatyo_bypass_fly.h"\n#include "placement_forward.h"\n#include "gatyo_aura.h"\n#include "gatyo_chat.h"\n#include "gatyo_pop.h"\n#include "gatyo_norender.h"\n#include "module_menu.h"')
replace('#include "gatyo_norender.h"\n#include "module_menu.h"', '#include "gatyo_norender.h"\n#include "item_counter.h"\n#include "module_menu.h"')
replace('#include "gatyo_aura.h"', '#include "gatyo_aura.h"\n#include "target_viz.h"')
replace('#include "module_menu.h"', '#include "module_menu.h"\nextern "C" JNIEXPORT void JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_setFly2LogPath(JNIEnv* env, jclass, jstring path) { if (!path) return; const char* chars = env->GetStringUTFChars(path, nullptr); if (chars) { eclient_fly2_adapter::setLogPath(chars); env->ReleaseStringUTFChars(path, chars); } }')
replace('#include "module_menu.h"', '#include "preview_adapter.h"\n#include "quick_commands.h"\n#include "module_menu.h"')
replace('#include "module_menu.h"', '''#include "module_menu.h"
extern "C" JNIEXPORT jint JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_takeCommandEdit(JNIEnv*, jclass) { return eclient_quick_commands::editRequest.exchange(-1); }
extern "C" JNIEXPORT jstring JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_getCommandEditText(JNIEnv* env, jclass, jint index) { auto text=eclient_quick_commands::editText(index); return env->NewStringUTF(text.c_str()); }
extern "C" JNIEXPORT void JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_submitCommandEdit(JNIEnv* env, jclass, jint index, jstring value) { if(!value)return; auto text=env->GetStringUTFChars(value,nullptr); if(text){eclient_quick_commands::submitEdit(index,text);env->ReleaseStringUTFChars(value,text);} }''')
replace('#include "module_menu.h"', '#include "module_menu.h"\nextern "C" JNIEXPORT void JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_setPreviewAssets(JNIEnv* env, jclass, jobject assets) { eclient_preview::setAssets(env, assets); }')
replace('#include "module_menu.h"', '#include "module_menu.h"\nextern "C" JNIEXPORT jstring JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_getShortcutRects(JNIEnv* env, jclass) { auto rects=eclient_module_menu::getShortcutRects(); return env->NewStringUTF(rects.c_str()); }')
replace('#include "module_menu.h"', '''#include "module_menu.h"
extern "C" JNIEXPORT jint JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_takeSearchEdit(JNIEnv*, jclass) { return eclient_panel::takeSearchEdit(); }
extern "C" JNIEXPORT jstring JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_getSearchEditText(JNIEnv* env, jclass) { auto text=eclient_panel::searchEditText(); return env->NewStringUTF(text.c_str()); }
extern "C" JNIEXPORT void JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_submitSearchEdit(JNIEnv* env, jclass, jstring value) { if(!value)return; auto text=env->GetStringUTFChars(value,nullptr); if(text){eclient_panel::submitSearchEdit(text);env->ReleaseStringUTFChars(value,text);} }''')
replace('#include "module_menu.h"', '#include "module_menu.h"\n#include "arraylist.h"\n#include "astral_config.h"\n#include "astral_theme_gatyo.h"\n#include "panel_gatyo.h"')
replace('#include "panel_gatyo.h"', '#include "panel_gatyo.h"\n#include "blockactor_crash_guard.h"')
# Anti-crash for block-entity rendering: install inside hack_thread, right after the
# pop-counter hooks, so it rides the same target-validation gate.
# Run cleanup even on E-Client's early panic/menu/death exits. The original
# tick runs first so its Creative Fly bookkeeping cannot undo Fly2 this frame.
normal_start = s.index('void *NormalTick(LocalPlayer *thiz) {')
normal_end = s.index('\nvoid *(*old_PlayerAuthInputPacket)', normal_start)
normal = s[normal_start:normal_end]
if normal.count('return old_NormalTick(thiz);') != 4:
    raise ValueError('unexpected E-Client NormalTick exits')
normal = normal.replace('return old_NormalTick(thiz);', 'return eclientFly2TickAndReturn(thiz, false);', 3)
normal = normal.replace('return old_NormalTick(thiz);', 'return eclientFly2TickAndReturn(thiz, true);', 1)
helper = '''static void* eclientFly2TickAndReturn(LocalPlayer* player, bool gameReady) {
    if (gameReady && player) {
        eclient_bypass_fly::MoveInputUpdate(player);
        eclient_bypass_fly::LookTrackBegin(player);
        eclient_bypass_fly::FlyOnNormalTick(player);
        eclient_bypass_fly::LookTrackEnd(player, false);
        eclient_bypass_fly::MoveInputRecord(player);
    } else { eclient_bypass_fly::reset(); eclient_gatyo_aura::reset(); }
    void* result = old_NormalTick(player);
    eclient_fly2_adapter::tick(player, gameReady);
    return result;
}
'''
s = s[:normal_start] + helper + normal + s[normal_end:]

# Gatyo BypassFly observes input before serialization and restores packet bits
# after the game's original writer. The confirmed combat calls remain separate.
replace('\tif (panic) return old_PlayerAuthInputPacket(a1, a2);', '\tif (panic) return old_PlayerAuthInputPacket(a1, a2);\n    eclient_bypass_fly::MoveInputOnAuthPacket(a1);')
replace('\treturn old_PlayerAuthInputPacket(a1, a2);', '    uint64_t flySavedBits[2];\n    eclient_bypass_fly::FlyFilterAuthBits(a1, flySavedBits);\n    void* flyResult = old_PlayerAuthInputPacket(a1, a2);\n    eclient_bypass_fly::FlyRestoreAuthBits(a1, flySavedBits);\n    return flyResult;')
replace('    if (panic) return old_Gravity(a1, a2, a3, a4, a5, a6);', '    if (panic) return old_Gravity(a1, a2, a3, a4, a5, a6);\n    eclient_bypass_fly::MoveInputOnGravity((void*)a4);')

# Gatyo's local-facing writes happen after E-Client's rotation logic, and the
# packet spoof runs after E-Client's yaw spoof, just as the source prioritizes it.
replace('    return old_Intersects(thiz, a2, a3);', '    if (thiz == localPlayer) eclient_gatyo_aura::applyLocal((LocalPlayer*)thiz);\n    return old_Intersects(thiz, a2, a3);')
replace('    uint64_t flySavedBits[2];', '    eclient_gatyo_aura::applyPacket(a1);\n    uint64_t flySavedBits[2];')
replace('\tstd::vector<Mob*> actors = myLevel->getRuntimeActorList();', '\tstd::vector<Mob*> actors = myLevel->getRuntimeActorList();\n    eclient_gatyo_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource);')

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
}''', '''eclient::compat::PlacementFn old_GameMode_FastBridge;
std::uint64_t GameMode_FastBridge(std::uintptr_t a0, std::uintptr_t a1, std::uintptr_t a2,
                                  std::uint32_t a3, std::uintptr_t a4, std::uintptr_t a5, std::uint32_t a6) {
    const eclient::compat::PlacementArgs args{a0,a1,a2,a3,a4,a5,a6};
    const auto result = eclient::compat::forwardPlacement(old_GameMode_FastBridge, args);
    // Preserve the original adapter's FastBridge return policy.
    return (!panic && fastBridge) ? 0 : result;
}''')
replace('oxorany("§l§0[§5E-Client§0]§r Good Luck, Have Fun!")', 'oxorany("[E-Client] Good luck and have fun!")')
start=s.index('JNIEXPORT jstring JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_getWindowRect(JNIEnv *env, jobject thiz) {')
end=s.index('\nvoid *(*old_Intersects)', start)
s=s[:start]+'''JNIEXPORT jstring JNICALL Java_com_mojang_minecraftpe_platforms_Platform2_getWindowRect(JNIEnv *env, jobject) {
    char result[128];
    snprintf(result, sizeof(result), "%d|%d|%d|%d", eclientX.load(), eclientY.load(), eclientW.load(), eclientH.load());
    return env->NewStringUTF(result);
}
''' + s[end:]
replace('    g_Initialized=false;', '    g_Initialized=false;\n    eclientW.store(0); eclientH.store(0); g_window = nullptr;')
# HUD extras: count every tick so the watermark can show an honest tick rate.
replace('\tCI = thiz;', '\tCI = thiz;\n    eclient_hud_extras::noteTick();')
replace('''    DobbyHook(reinterpret_cast<void*>((const void*(*)(...))dlsym(handle, OBFUSCATE("Java_com_mojang_minecraftpe_MainActivity_nativeKeyHandler"))), reinterpret_cast<void*>(new_Java_com_mojang_minecraftpe_MainActivity_nativeKeyHandler), reinterpret_cast<void**>(&old_Java_com_mojang_minecraftpe_MainActivity_nativeKeyHandler));
\thexPatches.NativeKeyHandler = MemoryPatch::createWithHex(MineLib, Offsets64::NativeKeyHandler, "C0 03 5F D6");
\thexPatches.NativeKeyHandler.Modify();''', '''    // The stock key handler is intentionally untouched in the injected build.''')
replace('''        mineMap = KittyMemory::getLibraryMap(MineLib);
\t\thandle = dlopen(OBFUSCATE("libminecraftpe.so"), RTLD_LAZY);
    } while (!mineMap.isValid());''', '''        mineMap = KittyMemory::getLibraryMap(MineLib);
        if (!mineMap.isValid()) usleep(250000);
    } while (!mineMap.isValid());
    handle = dlopen(OBFUSCATE("libminecraftpe.so"), RTLD_LAZY);
    if (!handle || !eclientValidateTarget()) {
        __android_log_print(ANDROID_LOG_ERROR, "EClient", "Target validation failed; no hooks installed");
        return nullptr;
    }''')
# Reuse the checked-in expected-byte list; never derive expected bytes from the running binary.
spec = importlib.util.spec_from_file_location('target', Path(__file__).with_name('check-eclient-target.py'))
mod = importlib.util.module_from_spec(spec); spec.loader.exec_module(mod)
lines = []
for name, hexbytes in mod.EXPECTED.items():
    data = ','.join('0x'+hexbytes[i:i+2] for i in range(0,len(hexbytes),2))
    lines.append(f'    {{ const unsigned char expected[] = {{{data}}}; auto address = getAbsoluteAddress(MineLib, Offsets64::{name}); if (!address || memcmp((void*)address, expected, sizeof(expected))) return false; }}')
validate = 'static bool eclientValidateTarget() {\n#if defined(__aarch64__)\n'+'\n'.join(lines)+'\n    return true;\n#else\n    return false;\n#endif\n}\n\n'
replace('void *hack_thread(void *) {', validate+'void *hack_thread(void *) {')
replace('    void* result = old_NormalTick(player);', '    if (gameReady) { eclient_quick_commands::flush(); eclient_chat::FlushSendQueue(); } else { eclient_quick_commands::clearQueue(); eclient_chat::ClearSendQueue(); eclient_pop::PopCounterReset(); }\n    void* result = old_NormalTick(player);')
# NoRender rides ClientInstance::onTick: before the panic cut so the developer options are restored on panic/menu.
replace('    eclient_hud_extras::noteTick();', '    eclient_hud_extras::noteTick();\n\teclient_norender::NoRenderOnClientTick(thiz);')
replace('    void* result = old_NormalTick(player);', '    if (gameReady) eclient_item_counter::tick(player);\n    void* result = old_NormalTick(player);')
# Include the combat modules and console in the default client. An explicit
# ECLIENT_COMBAT_LAB=0 remains available for isolated compatibility testing.
combat_lab = os.environ.get('ECLIENT_COMBAT_LAB', '1') != '0'
if combat_lab:
    replace('#include "gatyo_aura.h"', '#define ECLIENT_COMBAT_LAB 1\n#include "combat_lab.h"\n#include "gatyo_combat.h"\n#include "auto_use.h"\n#include "gatyo_fake.h"\n#include "gatyo_aura.h"')
    replace('\tA64HookFunction((void *)getAbsoluteAddress(MineLib, Offsets64::NormalTick)', '\teclient_fake::install();\n\tA64HookFunction((void *)getAbsoluteAddress(MineLib, Offsets64::NormalTick)')
    replace('    void* result = old_NormalTick(player);', '    if (!gameReady) { eclient_autouse::resetWorld(); eclient_combat_lab::cancelIfArmed(); eclient_gatyo::leaveWorld(); eclient_fake::resetWorld(); }\n    void* result = old_NormalTick(player);')
    replace('    eclient_gatyo_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource);', '    eclient_fake::tick(thiz, myLevel, myBlockSource, playerPos, actors);\n    eclient_autouse::tick(thiz, myGameMode, CI);\n    if (!eclient_autouse::busy()) eclient_gatyo_aura::tick(thiz, myLevel, myGameMode, actors, CI, myBlockSource);\n    else if (eclient_gatyo::cpvpActive()) eclient_gatyo::cpvpTrack(0, {});\n    if (!eclient_autouse::busy() && !eclient_gatyo::cpvpActive()) eclient_combat_lab::tick(thiz, myGameMode, playerPos, actors);\n    vec3_t eclientFakeTarget;\n    bool eclientHasFakeTarget = eclient_fake::target(eclientFakeTarget);\n    if (!eclient_autouse::busy()) { eclient_gatyo::tick(thiz, myLevel, myGameMode, myBlockSource, playerPos, CI, eclientHasFakeTarget ? &eclientFakeTarget : nullptr); eclient_gatyo::cpvpTick(thiz, myGameMode, myBlockSource, playerPos, CI, actors); } else { eclient_gatyo::tryTotem(thiz); }')
    replace('if (mobAura) {', 'if (mobAura && !eclient_gatyo::cpvpActive() && !eclient_autouse::busy()) {')
    replace('if (killAura) {', 'if (killAura && !eclient_gatyo::cpvpActive() && !eclient_autouse::busy()) {')
    replace('    const auto result = eclient::compat::forwardPlacement(old_GameMode_FastBridge, args);', '    const auto result = eclient_combat_lab::placementExperiment(old_GameMode_FastBridge, args);\n    if (eclient_autouse::traceUse.load()) eclient_console::log.add("Use trace: useItemOn called (result %llu)", (unsigned long long)result);')
    replace('\tRenderHook();', '\teclient_combat_lab::install();\n\teclient_pop::InstallHooks();\n\teclient_blockactor_guard::InstallHooks();\n\tRenderHook();')
# Feed NormalTick's entity list into the world-render scan (holes, all-ESP, pearls, log out spots).
tick_anchor = '\t\tif (!mobList.empty()) {'
if s.count(tick_anchor) != 1:
    raise ValueError('normal tick anchor not found')
s = s.replace(tick_anchor, '\t eclient_world_render::onNormalTick(thiz, myBlockSource, actors, *playerPos);\n' + tick_anchor, 1)
# Drop the world-render scan state when leaving the world.
in_menu_anchor = '\trenderOresESP.clear();\n    return old_InMainMenu('
if s.count(in_menu_anchor) != 1:
    raise ValueError('InMainMenu anchor not found')
s = s.replace(in_menu_anchor, '\trenderOresESP.clear();\n    eclient_world_render::worldRenderReset();\n    return old_InMainMenu(', 1)
p.write_text(s)
menu = jni / 'menu.h' 
m = menu.read_text()
def menu_replace(old, new, expected=1):
    global m
    if m.count(old) != expected:
        raise ValueError(f"unexpected menu source occurrence count: {m.count(old)} for {old[:80]!r}")
    m = m.replace(old, new)
m = m.replace('                        if (xrayDefault) RenderOreESP', '                        eclient_preview::draw(draw_list, CameraPos, currentFov, currentViewMatrix);\n' + ('                        eclient_fake::draw(draw_list, CameraPos, currentFov, currentViewMatrix);\n' if combat_lab else '') + '                        if (xrayDefault) RenderOreESP', 1)
# The classic tabbed window (and the intro pages before it) are replaced
# wholesale by the reimplemented ClickGUI: floating category windows, a top
# search bar and a reopen bubble. HUD elements keep drawing unchanged.
cg_start = m.index('\t ImGui::PushStyleVar(ImGuiStyleVar_WindowTitleAlign')
cg_end = m.index('\n\tif (CI != NULL) {', cg_start)
m = m[:cg_start] + '\t eclient_panel::draw();\n\t}\n' + m[cg_end:]
# Array List HUD: right edge of the screen, HUD screen only.
arraylist_anchor = '\n    if (enableRainbow) {'
if m.count(arraylist_anchor) != 1:
    raise ValueError('array list HUD anchor not found')
m = m.replace(arraylist_anchor, '\n    eclient_hud_extras::drawHud();\n    if (!inMenu && !panic) eclient_arraylist::draw();\n    if (enableRainbow) {', 1)
m = m.replace('    eclient_hud_extras::drawHud();\n', '    eclient_hud_extras::drawHud();\n    eclient_item_counter::draw();\n', 1)
# ESP health bar and gradient tracers live in menu_utils.h; world-space
# target marker and waypoints are queued with the ESP draw calls here.
m = m.replace('                        if (esp) RenderESP',
              '                        eclient_hud_extras::drawWorldMarks(draw_list, CameraPos, currentFov, currentViewMatrix);\n                        eclient_target_viz::draw(draw_list, CameraPos, currentFov, currentViewMatrix);\n                        eclient_world_render::draw(draw_list, CameraPos, currentFov, currentViewMatrix);\n                        if (esp) RenderESP', 1)
m = m.replace('\t          snprintf(textBuffer, sizeof(textBuffer), OBFUSCATE("Current position: %.2f, %.2f, %.2f"), playerPosX, playerPosY, playerPosZ);',
              '\t          if (eclientCoordsDecimals) snprintf(textBuffer, sizeof(textBuffer), OBFUSCATE("Current position: %.2f, %.2f, %.2f"), playerPosX, playerPosY, playerPosZ); else snprintf(textBuffer, sizeof(textBuffer), OBFUSCATE("Current position: %.0f, %.0f, %.0f"), playerPosX, playerPosY, playerPosZ);', 1)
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
           '            else if (player.isProtected) {\n                currentColor = IM_COL32(255, 0, 0, 255);\n            }\n            else if (eclientEspHealthColor) {\n                currentColor = ImGui::ColorConvertFloat4ToU32(eclient_world_render::espHealthColor(player.health / 20.0f));\n            }\n            else if (eclientEspPaletteColor) {\n                currentColor = ImGui::ColorConvertFloat4ToU32(eclient_world_render::espPaletteColor());\n            }')
# ESP: skip players whose position pointer is unavailable before any dereference.
mu_replace('    for (PlayerStruct& player : nearPlayerList) {\n        if (!player.isBot) {',
           '    for (PlayerStruct& player : nearPlayerList) {\n        if (!player.position) continue;\n        if (!player.isBot) {')
# ESP: distance-scaled outline thickness (and box line thickness below).
mu_replace('            float correctedPosY = player.position->y - 1.62f;',
           '            float distanceFactor = eclient_world_render::espDistanceFactor(cameraPos, player.position);\n            float correctedPosY = player.position->y - 1.62f;')
esp_start = u.index('            if (allVisible && espBox) {')
esp_end = u.index('\n            float verticalSpacing', esp_start)
esp_block = u[esp_start:esp_end].replace('outlineThickness', 'boxOutlineThickness')
esp_block = esp_block.replace('float boxThickness = 2.0f * scaleGlobal;', 'float boxThickness = 2.0f * scaleGlobal * distanceFactor;')
u = u[:esp_start] + '            float boxOutlineThickness = outlineThickness * distanceFactor;\n' + esp_block + u[esp_end:]
# ESP: totem pops next to the nametag.
mu_replace('                    std::vector<ColoredText> coloredText = convertMinecraftColorsToImGui(player.nameTag);\n\n                    float totalTextWidth = 0.0f;',
           '                    std::vector<ColoredText> coloredText = convertMinecraftColorsToImGui(player.nameTag);\n                    std::string popsText;\n                    if (eclientEspPops) {\n                        int pops = eclient_pop::popsOf(player.nickname);\n                        if (pops > 0) popsText = " " + std::to_string(pops) + " pops";\n                    }\n\n                    float totalTextWidth = 0.0f;')
mu_replace('                        totalTextWidth += width;\n                     }\n',
           '                        totalTextWidth += width;\n                     }\n                    if (!popsText.empty()) totalTextWidth += ImGui::CalcTextSize(popsText.c_str()).x;\n')
pops_anchor = '                         nameCurrentX += textSize.x;\n                     }\n                }'
pops_new = pops_anchor.replace('                     }', '                     }\n                     if (!popsText.empty()) {\n                         ImVec2 popsPos(nameCurrentX, nametagY);\n                         draw_list->AddText(nullptr, currentFontSize, ImVec2(popsPos.x - 1, popsPos.y - 1), outlineColor, popsText.c_str());\n                         draw_list->AddText(nullptr, currentFontSize, ImVec2(popsPos.x + 1, popsPos.y + 1), outlineColor, popsText.c_str());\n                         draw_list->AddText(nullptr, currentFontSize, ImVec2(popsPos.x - 1, popsPos.y + 1), outlineColor, popsText.c_str());\n                         draw_list->AddText(nullptr, currentFontSize, ImVec2(popsPos.x + 1, popsPos.y - 1), outlineColor, popsText.c_str());\n                         draw_list->AddText(nullptr, currentFontSize, popsPos, IM_COL32(255, 215, 0, 255), popsText.c_str());\n                     }', 1)
mu_replace(pops_anchor, pops_new)

mu_replace('                if (espPlatform) {',
           '                if (eclientEspHealthBar) {\n                    eclient_hud_extras::drawEspHealthBar(draw_list, screenTop, healthY, player.health);\n                }\n                if (espPlatform) {')
mu_replace('                    draw_list->AddLine(ImVec2(screenBottom.x, screenBottom.y), tracerEnd, currentColor, 2.0f * scaleGlobal);',
           '                    if (eclientTracerGradient) {\n                        eclient_hud_extras::gradientTracer(draw_list, ImVec2(screenBottom.x, screenBottom.y), tracerEnd, currentColor);\n                    } else {\n                        draw_list->AddLine(ImVec2(screenBottom.x, screenBottom.y), tracerEnd, currentColor, 2.0f * scaleGlobal);\n                    }')
mu.write_text(u)
mk = jni / 'Android.mk'
import shutil
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'menu' / 'module_menu.h', jni / 'module_menu.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'hud' / 'arraylist.h', jni / 'arraylist.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'hud' / 'hud_extras.h', jni / 'hud_extras.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'hud' / 'item_counter.h', jni / 'item_counter.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'hud' / 'world_render.h', jni / 'world_render.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'hud' / 'item_counter_icons.h', jni / 'item_counter_icons.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'hud' / 'target_viz.h', jni / 'target_viz.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'menu' / 'astral_config.h', jni / 'astral_config.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'menu' / 'astral_theme_gatyo.h', jni / 'astral_theme_gatyo.h')
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'menu' / 'panel_gatyo.h', jni / 'panel_gatyo.h')
if combat_lab:
    for file in ('combat_lab.h', 'live_console.h', 'gatyo_combat.h', 'gatyo_fake.h', 'fake_simulation.h', 'steve_skin.h', 'combat_modes.h'):
        shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'combat-lab' / file, jni / file)
    path = jni / 'module_menu.h'
    menu_source = path.read_text()
    for old, new in (
        ('INFO, COMBAT_CONSOLE, ', 'INFO, COMBAT_CONSOLE, CRYSTAL_AURA_TEST, AUTO_TOTEM_TEST, FAKE_PLAYER_TEST, AUTO_USE_TEST, '),
        ('static Module other[] = {{"Chat",nullptr,CHAT_MODULE,"Chat module with custom commands."},', 'static Module other[] = {{"Combat Console",nullptr,COMBAT_CONSOLE},{"Chat",nullptr,CHAT_MODULE,"Chat module with custom commands."},'),
        ('static Module combat[] = {{"Gatyo KillAura",', 'static Module combat[] = {{"Crystal Aura",nullptr,CRYSTAL_AURA_TEST},{"Auto Use",nullptr,AUTO_USE_TEST},{"Auto Totem",nullptr,AUTO_TOTEM_TEST},{"Fake Player",nullptr,FAKE_PLAYER_TEST},{"Gatyo KillAura",'),
        ('    else if (m.settings == SCHEMATIC_PREVIEW)', '    else if (m.settings == CRYSTAL_AURA_TEST) eclient_gatyo::crystalUI();\n    else if (m.settings == AUTO_USE_TEST) eclient_autouse::ui();\n    else if (m.settings == AUTO_TOTEM_TEST) eclient_gatyo::totemUI();\n    else if (m.settings == FAKE_PLAYER_TEST) eclient_fake::ui();\n    else if (m.settings == SCHEMATIC_PREVIEW)'),
    ):
        if menu_source.count(old) != 1: raise ValueError('unexpected combat lab menu source')
        menu_source = menu_source.replace(old, new, 1)
    menu_source = menu_source.replace('*m.toggle = !active;', '*m.toggle = !active; eclient_console::log.add("Module %s %s", m.name, *m.toggle ? "enabled" : "disabled");')
    path.write_text(menu_source)
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'compat' / 'placement_forward.h', jni / 'placement_forward.h')
for file in ('quick_commands.h', 'auto_use.h', 'use_state.h'):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'automation' / file, jni / file)
for file in ('preview_adapter.h', 'anchor.h', 'mcstructure.h', 'cube_mesh.h', 'cube_mesh.cpp', 'texture_catalog.h', 'texture_catalog.cpp'):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'schematic' / file, jni / file)
for file in ('fly2.h', 'fly2.cpp', 'fly2_adapter.h', 'fly2_limits.h', 'fly2_calculated.h', 'fly2_probe.h', 'gatyo_bypass_fly.h'):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'fly' / file, jni / file)
m = mk.read_text().replace('LOCAL_SRC_FILES := main.cpp \\', 'LOCAL_SRC_FILES := main.cpp \\\n    cube_mesh.cpp \\\n    texture_catalog.cpp \\\n    fly2.cpp \\').replace('LOCAL_MODULE    := eclient_host', 'LOCAL_MODULE    := eclient_host').replace('include $(BUILD_SHARED_LIBRARY)', 'LOCAL_LDFLAGS += -Wl,-z,max-page-size=16384\ninclude $(BUILD_SHARED_LIBRARY)')
mk.write_text(m)

# variables.h: declare the Gatyo world-render globals (before saveConfig, so the
# config writer and the load path below can persist them) and persist them in
# the E-Client JSON config. New modules keep their state across restarts like
# every other E-Client toggle.
vg = jni / 'variables.h'
v = vg.read_text()
if 'eclient_adapter_gatyo_visuals' not in v:
    globals_block = '''
// ---- eclient_adapter_gatyo_visuals: Gatyo visual modules ----
bool eclientScreenTint = false;
float eclientScreenTintColor[4] = {140 / 255.0f, 60 / 255.0f, 230 / 255.0f, 0.12f};
bool eclientChunkBorders = false;
bool eclientCustomText = false;
std::string eclientCustomTextValue = "E-Client";
float eclientCustomTextSize = 1.0f;
bool eclientHudImage = false;
float eclientHudImageScale = 1.0f, eclientHudImageOpacity = 1.0f;
bool eclientPearlTracker = false, eclientPearlPredict = true, eclientPearlOwner = true;
float eclientPearlColor[3] = {120 / 255.0f, 220 / 255.0f, 200 / 255.0f};
bool eclientLogSpot = false, eclientLogSpotNotify = true;
int eclientLogSpotMinutes = 5;
float eclientLogSpotColor[3] = {255 / 255.0f, 70 / 255.0f, 90 / 255.0f};
bool eclientDmgIndicators = false;
float eclientDmgSize = 1.0f, eclientDmgDuration = 1.2f;
int eclientDmgColorMode = 0;  // 0 classic, 1 palette, 2 custom
float eclientDmgColor[3] = {249 / 255.0f, 168 / 255.0f, 212 / 255.0f};
bool eclientEspPops = true, eclientEspHealthColor = false, eclientEspPaletteColor = false, eclientEspDistanceScale = false;
bool eclientHoleEsp = false, eclientHoleEspFill = true, eclientHoleEspOutline = true;
int eclientHoleEspRadiusH = 7, eclientHoleEspRadiusV = 6, eclientHoleEspDistance = 30;
float eclientHoleEspHeight = 0.75f, eclientHoleEspOpacity = 0.35f;
float eclientHoleBedrockColor[3] = {0.0f, 1.0f, 0.0f};
float eclientHoleObsidianColor[3] = {1.0f, 0.0f, 0.0f};
float eclientHoleMixedColor[3] = {1.0f, 1.0f, 0.0f};
bool eclientAllEsp = false, eclientAllEspPlayers = false, eclientAllEspMobs = false, eclientAllEspItems = false, eclientAllEspXp = false;
bool eclientAllEspCrystals = false, eclientAllEspTnt = false, eclientAllEspBoats = false, eclientAllEspMinecarts = false;
int eclientAllEspMode = 0;  // 0 box + tracer, 1 tracer only, 2 box only
int eclientAllEspRadius = 48, eclientAllEspYRange = 32, eclientAllEspBudget = 8192, eclientAllEspMaxBoxes = 400;
float eclientAllEspOpacity = 0.2f;
std::string eclientAllEspCustom;
std::vector<std::string> eclientAllEspSelected = {"chest", "trapped_chest", "ender_chest", "shulker_box", "barrel"};
bool eclientUiTooltips = true;
bool eclientUiBgImage = false;
float eclientUiBgImageOpacity = 0.5f;
// ---- end eclient_adapter_gatyo_visuals ----
'''
    save_block = '\tcfg["eclientScreenTint"] = eclientScreenTint;\n'
    save_block += '\tcfg["eclientScreenTintColor"] = json::array({eclientScreenTintColor[0], eclientScreenTintColor[1], eclientScreenTintColor[2], eclientScreenTintColor[3]});\n'
    save_block += '\tcfg["eclientChunkBorders"] = eclientChunkBorders;\n'
    save_block += '\tcfg["eclientCustomText"] = eclientCustomText;\n'
    save_block += '\tcfg["eclientCustomTextValue"] = eclientCustomTextValue;\n'
    save_block += '\tcfg["eclientCustomTextSize"] = eclientCustomTextSize;\n'
    save_block += '\tcfg["eclientHudImage"] = eclientHudImage;\n'
    save_block += '\tcfg["eclientHudImageScale"] = eclientHudImageScale;\n'
    save_block += '\tcfg["eclientHudImageOpacity"] = eclientHudImageOpacity;\n'
    save_block += '\tcfg["eclientPearlTracker"] = eclientPearlTracker;\n'
    save_block += '\tcfg["eclientPearlPredict"] = eclientPearlPredict;\n'
    save_block += '\tcfg["eclientPearlOwner"] = eclientPearlOwner;\n'
    save_block += '\tcfg["eclientPearlColor"] = json::array({eclientPearlColor[0], eclientPearlColor[1], eclientPearlColor[2]});\n'
    save_block += '\tcfg["eclientLogSpot"] = eclientLogSpot;\n'
    save_block += '\tcfg["eclientLogSpotNotify"] = eclientLogSpotNotify;\n'
    save_block += '\tcfg["eclientLogSpotMinutes"] = eclientLogSpotMinutes;\n'
    save_block += '\tcfg["eclientLogSpotColor"] = json::array({eclientLogSpotColor[0], eclientLogSpotColor[1], eclientLogSpotColor[2]});\n'
    save_block += '\tcfg["eclientDmgIndicators"] = eclientDmgIndicators;\n'
    save_block += '\tcfg["eclientDmgSize"] = eclientDmgSize;\n'
    save_block += '\tcfg["eclientDmgDuration"] = eclientDmgDuration;\n'
    save_block += '\tcfg["eclientDmgColorMode"] = eclientDmgColorMode;\n'
    save_block += '\tcfg["eclientDmgColor"] = json::array({eclientDmgColor[0], eclientDmgColor[1], eclientDmgColor[2]});\n'
    save_block += '\tcfg["eclientEspPops"] = eclientEspPops;\n'
    save_block += '\tcfg["eclientEspHealthColor"] = eclientEspHealthColor;\n'
    save_block += '\tcfg["eclientEspPaletteColor"] = eclientEspPaletteColor;\n'
    save_block += '\tcfg["eclientEspDistanceScale"] = eclientEspDistanceScale;\n'
    save_block += '\tcfg["eclientHoleEsp"] = eclientHoleEsp;\n'
    save_block += '\tcfg["eclientHoleEspFill"] = eclientHoleEspFill;\n'
    save_block += '\tcfg["eclientHoleEspOutline"] = eclientHoleEspOutline;\n'
    save_block += '\tcfg["eclientHoleEspRadiusH"] = eclientHoleEspRadiusH;\n'
    save_block += '\tcfg["eclientHoleEspRadiusV"] = eclientHoleEspRadiusV;\n'
    save_block += '\tcfg["eclientHoleEspDistance"] = eclientHoleEspDistance;\n'
    save_block += '\tcfg["eclientHoleEspHeight"] = eclientHoleEspHeight;\n'
    save_block += '\tcfg["eclientHoleEspOpacity"] = eclientHoleEspOpacity;\n'
    save_block += '\tcfg["eclientHoleBedrockColor"] = json::array({eclientHoleBedrockColor[0], eclientHoleBedrockColor[1], eclientHoleBedrockColor[2]});\n'
    save_block += '\tcfg["eclientHoleObsidianColor"] = json::array({eclientHoleObsidianColor[0], eclientHoleObsidianColor[1], eclientHoleObsidianColor[2]});\n'
    save_block += '\tcfg["eclientHoleMixedColor"] = json::array({eclientHoleMixedColor[0], eclientHoleMixedColor[1], eclientHoleMixedColor[2]});\n'
    save_block += '\tcfg["eclientAllEsp"] = eclientAllEsp;\n'
    save_block += '\tcfg["eclientAllEspMode"] = eclientAllEspMode;\n'
    save_block += '\tcfg["eclientAllEspRadius"] = eclientAllEspRadius;\n'
    save_block += '\tcfg["eclientAllEspYRange"] = eclientAllEspYRange;\n'
    save_block += '\tcfg["eclientAllEspBudget"] = eclientAllEspBudget;\n'
    save_block += '\tcfg["eclientAllEspMaxBoxes"] = eclientAllEspMaxBoxes;\n'
    save_block += '\tcfg["eclientAllEspOpacity"] = eclientAllEspOpacity;\n'
    save_block += '\tcfg["eclientAllEspCustom"] = eclientAllEspCustom;\n'
    save_block += '\tcfg["eclientAllEspSelected"] = eclientAllEspSelected;\n'
    save_block += '\tcfg["eclientAllEspPlayers"] = eclientAllEspPlayers;\n'
    save_block += '\tcfg["eclientAllEspMobs"] = eclientAllEspMobs;\n'
    save_block += '\tcfg["eclientAllEspItems"] = eclientAllEspItems;\n'
    save_block += '\tcfg["eclientAllEspXp"] = eclientAllEspXp;\n'
    save_block += '\tcfg["eclientAllEspCrystals"] = eclientAllEspCrystals;\n'
    save_block += '\tcfg["eclientAllEspTnt"] = eclientAllEspTnt;\n'
    save_block += '\tcfg["eclientAllEspBoats"] = eclientAllEspBoats;\n'
    save_block += '\tcfg["eclientAllEspMinecarts"] = eclientAllEspMinecarts;\n'
    save_block += '\tcfg["eclientUiTooltips"] = eclientUiTooltips;\n'
    save_block += '\tcfg["eclientUiBgImage"] = eclientUiBgImage;\n'
    save_block += '\tcfg["eclientUiBgImageOpacity"] = eclientUiBgImageOpacity;\n'
    save_anchor = '\tcfg["esp"] = esp;\n'
    if v.count(save_anchor) != 1:
        raise ValueError('variables save anchor not found')
    v = v.replace(save_anchor, save_anchor + save_block, 1)
    load_block = '\teclientScreenTint = cfg.value("eclientScreenTint", eclientScreenTint);\n'
    load_block += '\tif (cfg.contains("eclientScreenTintColor") && cfg["eclientScreenTintColor"].is_array()) { for (int i = 0; i < 4 && i < (int)cfg["eclientScreenTintColor"].size(); i++) eclientScreenTintColor[i] = cfg["eclientScreenTintColor"][i].get<float>(); }\n'
    load_block += '\teclientChunkBorders = cfg.value("eclientChunkBorders", eclientChunkBorders);\n'
    load_block += '\teclientCustomText = cfg.value("eclientCustomText", eclientCustomText);\n'
    load_block += '\teclientCustomTextValue = cfg.value("eclientCustomTextValue", eclientCustomTextValue);\n'
    load_block += '\teclientCustomTextSize = cfg.value("eclientCustomTextSize", eclientCustomTextSize);\n'
    load_block += '\teclientHudImage = cfg.value("eclientHudImage", eclientHudImage);\n'
    load_block += '\teclientHudImageScale = cfg.value("eclientHudImageScale", eclientHudImageScale);\n'
    load_block += '\teclientHudImageOpacity = cfg.value("eclientHudImageOpacity", eclientHudImageOpacity);\n'
    load_block += '\teclientPearlTracker = cfg.value("eclientPearlTracker", eclientPearlTracker);\n'
    load_block += '\teclientPearlPredict = cfg.value("eclientPearlPredict", eclientPearlPredict);\n'
    load_block += '\teclientPearlOwner = cfg.value("eclientPearlOwner", eclientPearlOwner);\n'
    load_block += '\tif (cfg.contains("eclientPearlColor") && cfg["eclientPearlColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["eclientPearlColor"].size(); i++) eclientPearlColor[i] = cfg["eclientPearlColor"][i].get<float>(); }\n'
    load_block += '\teclientLogSpot = cfg.value("eclientLogSpot", eclientLogSpot);\n'
    load_block += '\teclientLogSpotNotify = cfg.value("eclientLogSpotNotify", eclientLogSpotNotify);\n'
    load_block += '\teclientLogSpotMinutes = cfg.value("eclientLogSpotMinutes", eclientLogSpotMinutes);\n'
    load_block += '\tif (cfg.contains("eclientLogSpotColor") && cfg["eclientLogSpotColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["eclientLogSpotColor"].size(); i++) eclientLogSpotColor[i] = cfg["eclientLogSpotColor"][i].get<float>(); }\n'
    load_block += '\teclientDmgIndicators = cfg.value("eclientDmgIndicators", eclientDmgIndicators);\n'
    load_block += '\teclientDmgSize = cfg.value("eclientDmgSize", eclientDmgSize);\n'
    load_block += '\teclientDmgDuration = cfg.value("eclientDmgDuration", eclientDmgDuration);\n'
    load_block += '\teclientDmgColorMode = cfg.value("eclientDmgColorMode", eclientDmgColorMode);\n'
    load_block += '\tif (cfg.contains("eclientDmgColor") && cfg["eclientDmgColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["eclientDmgColor"].size(); i++) eclientDmgColor[i] = cfg["eclientDmgColor"][i].get<float>(); }\n'
    load_block += '\teclientEspPops = cfg.value("eclientEspPops", eclientEspPops);\n'
    load_block += '\teclientEspHealthColor = cfg.value("eclientEspHealthColor", eclientEspHealthColor);\n'
    load_block += '\teclientEspPaletteColor = cfg.value("eclientEspPaletteColor", eclientEspPaletteColor);\n'
    load_block += '\teclientEspDistanceScale = cfg.value("eclientEspDistanceScale", eclientEspDistanceScale);\n'
    load_block += '\teclientHoleEsp = cfg.value("eclientHoleEsp", eclientHoleEsp);\n'
    load_block += '\teclientHoleEspFill = cfg.value("eclientHoleEspFill", eclientHoleEspFill);\n'
    load_block += '\teclientHoleEspOutline = cfg.value("eclientHoleEspOutline", eclientHoleEspOutline);\n'
    load_block += '\teclientHoleEspRadiusH = cfg.value("eclientHoleEspRadiusH", eclientHoleEspRadiusH);\n'
    load_block += '\teclientHoleEspRadiusV = cfg.value("eclientHoleEspRadiusV", eclientHoleEspRadiusV);\n'
    load_block += '\teclientHoleEspDistance = cfg.value("eclientHoleEspDistance", eclientHoleEspDistance);\n'
    load_block += '\teclientHoleEspHeight = cfg.value("eclientHoleEspHeight", eclientHoleEspHeight);\n'
    load_block += '\teclientHoleEspOpacity = cfg.value("eclientHoleEspOpacity", eclientHoleEspOpacity);\n'
    load_block += '\tif (cfg.contains("eclientHoleBedrockColor") && cfg["eclientHoleBedrockColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["eclientHoleBedrockColor"].size(); i++) eclientHoleBedrockColor[i] = cfg["eclientHoleBedrockColor"][i].get<float>(); }\n'
    load_block += '\tif (cfg.contains("eclientHoleObsidianColor") && cfg["eclientHoleObsidianColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["eclientHoleObsidianColor"].size(); i++) eclientHoleObsidianColor[i] = cfg["eclientHoleObsidianColor"][i].get<float>(); }\n'
    load_block += '\tif (cfg.contains("eclientHoleMixedColor") && cfg["eclientHoleMixedColor"].is_array()) { for (int i = 0; i < 3 && i < (int)cfg["eclientHoleMixedColor"].size(); i++) eclientHoleMixedColor[i] = cfg["eclientHoleMixedColor"][i].get<float>(); }\n'
    load_block += '\teclientAllEsp = cfg.value("eclientAllEsp", eclientAllEsp);\n'
    load_block += '\teclientAllEspMode = cfg.value("eclientAllEspMode", eclientAllEspMode);\n'
    load_block += '\teclientAllEspRadius = cfg.value("eclientAllEspRadius", eclientAllEspRadius);\n'
    load_block += '\teclientAllEspYRange = cfg.value("eclientAllEspYRange", eclientAllEspYRange);\n'
    load_block += '\teclientAllEspBudget = cfg.value("eclientAllEspBudget", eclientAllEspBudget);\n'
    load_block += '\teclientAllEspMaxBoxes = cfg.value("eclientAllEspMaxBoxes", eclientAllEspMaxBoxes);\n'
    load_block += '\teclientAllEspOpacity = cfg.value("eclientAllEspOpacity", eclientAllEspOpacity);\n'
    load_block += '\teclientAllEspCustom = cfg.value("eclientAllEspCustom", eclientAllEspCustom);\n'
    load_block += '\tif (cfg.contains("eclientAllEspSelected") && cfg["eclientAllEspSelected"].is_array()) {\n'
    load_block += '\t\teclientAllEspSelected.clear();\n'
    load_block += '\t\tfor (const auto& entry : cfg["eclientAllEspSelected"]) { if (entry.is_string()) eclientAllEspSelected.push_back(entry.get<std::string>()); }\n'
    load_block += '\t}\n'
    load_block += '\teclientAllEspPlayers = cfg.value("eclientAllEspPlayers", eclientAllEspPlayers);\n'
    load_block += '\teclientAllEspMobs = cfg.value("eclientAllEspMobs", eclientAllEspMobs);\n'
    load_block += '\teclientAllEspItems = cfg.value("eclientAllEspItems", eclientAllEspItems);\n'
    load_block += '\teclientAllEspXp = cfg.value("eclientAllEspXp", eclientAllEspXp);\n'
    load_block += '\teclientAllEspCrystals = cfg.value("eclientAllEspCrystals", eclientAllEspCrystals);\n'
    load_block += '\teclientAllEspTnt = cfg.value("eclientAllEspTnt", eclientAllEspTnt);\n'
    load_block += '\teclientAllEspBoats = cfg.value("eclientAllEspBoats", eclientAllEspBoats);\n'
    load_block += '\teclientAllEspMinecarts = cfg.value("eclientAllEspMinecarts", eclientAllEspMinecarts);\n'
    load_block += '\teclientUiTooltips = cfg.value("eclientUiTooltips", eclientUiTooltips);\n'
    load_block += '\teclientUiBgImage = cfg.value("eclientUiBgImage", eclientUiBgImage);\n'
    load_block += '\teclientUiBgImageOpacity = cfg.value("eclientUiBgImageOpacity", eclientUiBgImageOpacity);\n'
    load_anchor = '\tesp = cfg.value("esp", esp);\n'
    if v.count(load_anchor) != 1:
        raise ValueError('variables load anchor not found')
    v = v.replace(load_anchor, load_anchor + load_block, 1)
    save_anchor2 = 'void saveConfig(std::string path) {'
    if v.count(save_anchor2) != 1:
        raise ValueError('saveConfig anchor not found')
    v = v.replace(save_anchor2, globals_block + '\n' + save_anchor2, 1)
    vg.write_text(v)

for file in ('gatyo_aura.h', 'gatyo_rotation.h', 'flora_gatyo.h'):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'gatyo-aura' / file, jni / file)
for file in ('gatyo_chat.h', 'gatyo_pop.h', 'gatyo_norender.h'):
    shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'gatyo-modules' / file, jni / file)
shutil.copyfile(Path(__file__).resolve().parent.parent / 'eclient-adapter' / 'blockactor-guard' / 'blockactor_crash_guard.h', jni / 'blockactor_crash_guard.h')
