#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>
// Included after the variables and Fly2 adapter. All toggles reference the
// existing module variables; category selection never toggles a module.
//
// Notifications are gated by the Notifications module: the macro reroutes
// every later call site (this file, hotkeys and the upstream frame code) to
// the wrapper below, which no-ops while notifications are disabled.
static void astral_ui_notify(const std::string& text, float duration, ImVec4 line_color) {
    if (astralNotifs) AddNotification(text, duration, line_color);
}
#define AddNotification astral_ui_notify
#include "setting_desc.h"
namespace astral_module_menu {
struct Module { const char* name; bool* toggle; int settings; const char* desc = nullptr; };
enum { SIMPLE, FLY2, BYPASS_FLY, GATYO_FLY, GATYO_AURA, AURA, MOBAURA, HITBOX, AUTOCLICK, XRAY, ESP, FOV, POSITION, PLAYERS, SPEED, WATER, LAVA, JUMP, GRAVITY, CHAMS, FOG, FONT, LAN, CONFIG, SHORTCUTS, SHORTCUT_UP, SHORTCUT_DOWN, SCHEMATIC_PREVIEW, QUICK_COMMANDS, HOTKEYS, PLAYER_LIST, INFO, WATERMARK, TARGET_HUD, INFO_PANEL, WAYPOINTS, CHAT_MODULE, POP_COUNTER, NO_RENDER, ITEM_COUNTER, ESP_HEALTH_COLOR, ESP_PALETTE_COLOR, ESP_DISTANCE_SCALE, ESP_POPS, DAMAGE_INDICATORS, PEARL_TRACKER, LOG_SPOT, CHUNK_BORDERS, SCREEN_TINT, HOLE_ESP, ALL_ESP, CUSTOM_TEXT, HUD_IMAGE, UI_TOOLTIPS, UI_BG_IMAGE, POP_SOUND, WIHK_AURA, KEYBINDS };
static bool arrayList = true;
static bool shortcutLock = false;
static Module movement[] = {
    {"Fly2",nullptr,FLY2,"Vanilla-style fly that the server does not flag."},{"Bypass Fly",nullptr,BYPASS_FLY,"Legacy fly bypass for outdated servers."},{"Gatyo Fly",nullptr,GATYO_FLY,"Fly physics ported from Gatyo."},{"Fly Dynamic",&astral_bypass_fly::flyDynamic,SIMPLE,"Change the fly speed on the fly."},{"Fly Anti-Kick",&astral_bypass_fly::flyAntiKick,SIMPLE,"Stops the server from kicking you mid-air."},{"Speed",nullptr,SPEED,"Multiplies sprint speed."},{"Water Speed",nullptr,WATER,"Multiplies movement speed in water."},{"Lava Speed",nullptr,LAVA,"Multiplies movement speed in lava."},{"Jump",nullptr,JUMP,"Multiplies jump height."},{"Gravity",nullptr,GRAVITY,"Changes gravity strength."},{"Creative Fly",&creativeFly,SIMPLE,"Fly as if in creative mode."},{"Force Creative Fly",&forceCreativeFly,SIMPLE,"Fly in creative style even on survival worlds."},
    {"Ladder Fly",&ladderFly,SIMPLE,"Climb ladders as if flying."},{"Damage Fly",&damageFly,SIMPLE,"Launch yourself with velocity after damage."},{"Always Sprint",&alwaysSprinting,SIMPLE,"Never stop sprinting."},
    {"No SlowDown",&noSlowDown,SIMPLE,"Cancels slowdowns from items and blocks."},{"No Web",&offSlowdownTrigger,SIMPLE,"Walk through cobwebs unslowed."},{"No Jump Delay",&noJumpDelay,SIMPLE,"Removes the delay between jumps."},
    {"Fast Fall",&fastFall,SIMPLE,"Fall faster than normal."},{"Step",&step,SIMPLE,"Walk up blocks without jumping."},{"Noclip",&noclip,SIMPLE,"Pass through blocks."},{"No Water",&offWaterTrigger,SIMPLE,"Removes water slowdown."},
    {"Strafe",&strafe,SIMPLE,"Move sideways while keeping your facing direction."},{"No Drowning",&offDrown,SIMPLE,"Never take drowning damage."}
};

static Module combat[] = {{"Gatyo KillAura",nullptr,GATYO_AURA,"Crystal-accurate aura ported from Gatyo."},{"WIHK KillAura",nullptr,WIHK_AURA,"Separate killaura ported from NIBIRU. Never runs while the Gatyo aura is on."},{"KillAura",&killAura,AURA,"The original aura with rotations."},{"MobAura",&mobAura,MOBAURA,"Targets mobs instead of players."},{"HitBox",&hitBox,HITBOX,"Enlarges your hitbox for easier hits."},
    {"Kill Near Items",&killItems,SIMPLE,"Attacks dropped item entities."},{"Anti Fireball",&antiFireball,SIMPLE,"Destroys incoming fireballs."},
    {"Auto Clicker",&autoClicker,AUTOCLICK,"Clicks automatically at a fixed delay."},{"Anti Knockback",&antiKnockback,SIMPLE,"Cancels knockback applied to you."},{"Anti Bot",&antiBot,SIMPLE,"Ignores fake players while fighting."}};

static Module building[] = {{"Schematic Preview",nullptr,SCHEMATIC_PREVIEW,"Ghost preview of a loaded schematic placement."},{"Auto Mine",&clickAutoMine,SIMPLE,"Mines the block you are looking at automatically."},{"Auto Build",&fastBridge,SIMPLE,"Places bridging blocks automatically while sneaking."},{"Block Reach",&blockReach,SIMPLE,"Extends your block placement and breaking reach."}};

static Module visuals[] = {{"Array List",&arrayList,SIMPLE,"Shows the enabled modules on the right edge of the screen."},{"Fog",nullptr,FOG,"Configures the render distance fog."},{"Font size",nullptr,FONT,"Changes the size of the menu text."},{"Chams",nullptr,CHAMS,"See players through walls."},{"Xray",&xrayDefault,XRAY,"Renders ores through stone."},
    {"No Render",nullptr,NO_RENDER,"Hides selected particles and entities."},{"ESP",&esp,ESP,"Boxes, tracers and nametags for nearby players."},{"ESP Health Bar",&astralEspHealthBar,SIMPLE,"Draws a health bar under the player's box."},{"ESP Health Gradient",&astralEspHealthGradient,SIMPLE,"Colors the ESP health bar by health."},{"Tracer Gradient",&astralTracerGradient,SIMPLE,"Fades the tracer line toward the target."},
    {"ESP Health Color",&astralEspHealthColor,ESP_HEALTH_COLOR,"Colors the ESP outline by the health of the target."},{"ESP Palette Color",&astralEspPaletteColor,ESP_PALETTE_COLOR,"Colors the ESP outline with the Astral accent color."},{"ESP Distance Scale",&astralEspDistanceScale,ESP_DISTANCE_SCALE,"Scales the ESP outline thickness with distance."},{"ESP Pops",&astralEspPops,ESP_POPS,"Shows totem pops next to the player's nametag."},
    {"Damage Indicators",&astralDmgIndicators,DAMAGE_INDICATORS,"Floating damage and heal numbers on players."},{"Waypoints",&astralWaypoints,WAYPOINTS,"World markers with distance, stored between sessions."},{"Unlimited FOV",&astralCustomFov,SIMPLE,"Removes the server's FOV changes."},
    {"FOV",&enableFov,FOV,"Sets the camera field of view."},{"FullBright",&fullBright,SIMPLE,"Maximum brightness everywhere."},{"FPS Boost",&osmtBoost,SIMPLE,"Lowers render load for more frames."},
    {"Freelook",&look360,SIMPLE,"Look around without moving your character."},{"No Hurt Cam",&noHurtCam,SIMPLE,"Disables the camera shake when hurt."},{"No Cam Distortion",&noCamDist,SIMPLE,"Disables the camera distortion effect."},
    {"No Boat Rotation Limit",&noBoatRotation,SIMPLE,"Removes the boat turn limit."},{"No Sleep Vignette",&noCamSleep,SIMPLE,"Removes the dark edges while sleeping."},
    {"Place Camera",&placeCam,SIMPLE,"Positions the camera when placing blocks."},{"Anti Invisible",&antiInvis,SIMPLE,"Renders invisible players."},{"Derp",&derp,SIMPLE,"Spins your head constantly."},
    {"No Blur",&noBlur,SIMPLE,"Disables the menu blur behind the ClickGUI."},{"Anti Blindness",&antiBlind,SIMPLE,"Cancels blindness effects."},{"Paperdoll",&showPaperdoll,SIMPLE,"Shows the third-person model of your character."},
    {"No Cave Vignette",&noCaveVignette,SIMPLE,"Removes the dark edges in caves."},{"Death Position",&deathPosition,SIMPLE,"Marks where you died and your dropped items."},
    {"Show Position",&showPosition,POSITION,"Draws your coordinates on the screen."},{"Near Players",&playerNear,PLAYERS,"Lists nearby players and their distance."},
    {"Pearl Tracker",&astralPearlTracker,PEARL_TRACKER,"Draws ender pearl flight paths and landing spots."},{"Log Spot",&astralLogSpot,LOG_SPOT,"Marks where a player logged out for a while."},
    {"Chunk Borders",&astralChunkBorders,CHUNK_BORDERS,"Draws the outline of the chunk you are standing in."},{"Screen Tint",&astralScreenTint,SCREEN_TINT,"Washes the screen in a custom color and alpha."},
    {"Hole ESP",&astralHoleEsp,HOLE_ESP,"Marks safe holes at your height."},{"All ESP",&astralAllEsp,ALL_ESP,"Marks chosen blocks and entities with boxes and tracers."}};

static Module hud[] = {{"Watermark",&astralWatermark,WATERMARK,"Shows the Astral watermark."},{"FPS Graph",&astralFpsGraph,SIMPLE,"Draws a frame rate graph."},{"Target HUD",&astralTargetHud,TARGET_HUD,"Information about the player you are fighting."},{"Item Counter",nullptr,ITEM_COUNTER,"Counts totems, gapples and crystals you carry."},{"Info Panel",&astralInfoPanel,INFO_PANEL,"Speed and movement direction panel."},{"Session HUD",&astralSessionHud,SIMPLE,"Time played and session stats."},{"Decimal coords",&astralCoordsDecimals,SIMPLE,"Show coordinates with decimals instead of integers."},
    {"Custom Text",&astralCustomText,CUSTOM_TEXT,"Your own text drawn on the screen."},{"HUD Image",&astralHudImage,HUD_IMAGE,"Your own image drawn on the screen."}};

static Module other[] = {{"Chat",nullptr,CHAT_MODULE,"Chat module with custom commands."},{"Pop Counter",nullptr,POP_COUNTER,"Counts totems popped by players and announces them."},{"Pop Sound",nullptr,POP_SOUND,"Totem, crystal, hit and kill sounds for your attacks."},{"Keybinds",nullptr,KEYBINDS,"HUD buttons that toggle modules or send quick commands."},{"Hotkeys",nullptr,HOTKEYS,"Keyboard shortcuts for the modules you choose."},{"Player List",nullptr,PLAYER_LIST,"Shows the player list the server sent you."},{"Info",nullptr,INFO,"Client and connection information."},{"LAN",nullptr,LAN,"Host a LAN world from a server."},{"Config",nullptr,CONFIG,"Save and load your Astral configuration."},{"Notifications",&astralNotifs,SIMPLE,"Toast notifications for module changes and events."},{"UI Animations",&astralUiAnimations,SIMPLE,"Ambient animations in the menu."},{"Marketplace",&unlockMarket,SIMPLE,"Unlocks the Marketplace."},{"Fast Drop",&fastDrop,SIMPLE,"Drops items from your inventory faster."},{"No Emote Cooldown",&noEmoteCooldown,SIMPLE,"Spam emotes without a cooldown."},
    {"Tooltips",&astralUiTooltips,UI_TOOLTIPS,"Show what a module does while holding over it."},{"Background Image",&astralUiBgImage,UI_BG_IMAGE,"Your own image behind the ClickGUI windows."}};

static Module actions[] = {{"Fly up (hold)",nullptr,SHORTCUT_UP,"Hold to fly upward."},{"Fly down (hold)",nullptr,SHORTCUT_DOWN,"Hold to fly downward."}};

static int selected[8] = {0,0,0,0,0,0,0,0};
static Module* list(int category, int& count) {
#define LIST(n, a) case n: count = IM_ARRAYSIZE(a); return a
    switch (category) { LIST(0,movement); LIST(1,combat); LIST(2,building); LIST(4,visuals); LIST(6,other); LIST(7,hud); default: count=0; return nullptr; }
#undef LIST
}
static Module* shortcutList(int category,int& count) {
    if(category==99){count=IM_ARRAYSIZE(actions);return actions;}
    return list(category,count);
}
// Touch shortcuts follow Gatyo's model: one independent touch rectangle per
// floating ImGui button, with configurable modules, quick commands, dragging
// and locking. quickCommands buttons (category 98) carry the command text in
// Shortcut::payload instead of a registry index, like Gatyo stores "!cmd ..."
// keys — indices into the command list would go stale when it is edited.
struct Shortcut {int category,index;float x,y;std::string payload = {};};
static const int kShortcutCommand = 98;  // category for quick-command buttons
static std::vector<Shortcut> shortcuts;
static bool shortcutLoaded=false,shortcutDragged=false;
static float shortcutScale=1.0f,shortcutOpacity=.85f;
static std::mutex shortcutRectsMutex;static std::string shortcutRects;
static std::string shortcutsPath(){return std::string("/data/data/")+GameName+"/xal/shortcuts.json";}
static bool shortcutSupported(const Module& m) {
    if(m.toggle)return true;
    if(m.settings==FLY2 || m.settings==BYPASS_FLY || m.settings==GATYO_FLY || m.settings==CHAT_MODULE || m.settings==POP_COUNTER || m.settings==POP_SOUND || m.settings==NO_RENDER || m.settings==GATYO_AURA || m.settings==SHORTCUT_UP || m.settings==SHORTCUT_DOWN || m.settings==ITEM_COUNTER || m.settings==WIHK_AURA)return true;
#ifdef ASTRAL_COMBAT_LAB
    if(m.settings==CRYSTAL_AURA || m.settings==CRYSTAL_AURA_X || m.settings==AUTO_TOTEM || m.settings==FAKE_PLAYER)return true;
#endif
    return false;
}
static bool shortcutState(const Module& m) {
    if(m.toggle)return *m.toggle;
    if(m.settings==FLY2)return astral_fly2_adapter::enabled.load();
    if(m.settings==BYPASS_FLY)return astral_bypass_fly::bypassFly.load();
    if(m.settings==GATYO_FLY)return astral_bypass_fly::gatoFly;
    if(m.settings==CHAT_MODULE)return chatModule;
    if(m.settings==POP_COUNTER)return popCounter;
    if(m.settings==POP_SOUND)return popSound;
    if(m.settings==NO_RENDER)return noRender;
    if(m.settings==ITEM_COUNTER)return itemCounter;
    if(m.settings==GATYO_AURA)return astral_gatyo_aura::enabled.load();
    if(m.settings==WIHK_AURA)return astral_wihk_aura::enabled.load();
#ifdef ASTRAL_COMBAT_LAB
    if(m.settings==CRYSTAL_AURA)return autoCrystal;
    if(m.settings==CRYSTAL_AURA_X)return autoCrystalX;
    if(m.settings==AUTO_TOTEM)return astral_gatyo::autoTotem.load();
    if(m.settings==FAKE_PLAYER)return astral_fake::status.load()!=0;
#endif
    return false;
}
static void shortcutToggle(const Module& m) {
    if(m.toggle){*m.toggle=!*m.toggle;return;}
    bool value=!shortcutState(m);
    if(m.settings==FLY2)astral_fly2_adapter::enabled.store(value);
    else if(m.settings==BYPASS_FLY)astral_bypass_fly::bypassFly.store(value);
    else if(m.settings==GATYO_FLY)astral_bypass_fly::gatoFly=value;
    else if(m.settings==CHAT_MODULE)chatModule=value;
    else if(m.settings==POP_COUNTER)popCounter=value;
    else if(m.settings==POP_SOUND)popSound=value;
    else if(m.settings==NO_RENDER)noRender=value;
    else if(m.settings==ITEM_COUNTER)itemCounter=value;
    else if(m.settings==GATYO_AURA)astral_gatyo_aura::enabled.store(value);
    else if(m.settings==WIHK_AURA)astral_wihk_aura::enabled.store(value);
#ifdef ASTRAL_COMBAT_LAB
    else if(m.settings==CRYSTAL_AURA)autoCrystal=value;
    else if(m.settings==CRYSTAL_AURA_X)autoCrystalX=value;
    else if(m.settings==AUTO_TOTEM)astral_gatyo::autoTotem.store(value);
    else if(m.settings==FAKE_PLAYER)astral_fake::request.store(value?1:2);
#endif
}
static void saveShortcuts(){
    try {json root;root["locked"]=shortcutLock;root["scale"]=shortcutScale;root["opacity"]=shortcutOpacity;root["buttons"]=json::array();
        for(const auto& b:shortcuts){if(b.category==kShortcutCommand){if(!b.payload.empty())root["buttons"].push_back({b.category,b.payload,b.x,b.y});continue;}
            int count=0;Module* modules=shortcutList(b.category,count);if(modules && b.index>=0 && b.index<count)root["buttons"].push_back({b.category,modules[b.index].name,b.x,b.y});}
        std::error_code ec;fs::create_directories(std::string("/data/data/")+GameName+"/xal",ec);
        std::ofstream out(shortcutsPath(),std::ios::trunc);if(out)out<<root.dump(2);
    }catch(const std::exception&){}
}
static void loadShortcuts(){
    if(shortcutLoaded)return;shortcutLoaded=true;
    try {std::ifstream in(shortcutsPath());if(!in)return;json root;in>>root;
        shortcutLock=root.value("locked",false);shortcutScale=std::clamp(root.value("scale",1.f),.6f,2.f);shortcutOpacity=std::clamp(root.value("opacity",.85f),.2f,1.f);
        if(!root.contains("buttons") || !root["buttons"].is_array())return;
        for(auto& value:root["buttons"]) {if(shortcuts.size()>=12)break;if(!value.is_array() || value.size()!=4)continue;
            int category=value[0].get<int>();std::string name=value[1].get<std::string>();float x=value[2].get<float>(),y=value[3].get<float>();
            if(!std::isfinite(x)||!std::isfinite(y))continue;
            if(category==kShortcutCommand){if(name.size()<2||name.size()>256||name[0]!='/')continue;shortcuts.push_back({category,0,x,y,name});continue;}
            int count=0;auto modules=shortcutList(category,count);for(int i=0;modules && i<count;i++)if(name==modules[i].name && shortcutSupported(modules[i])){shortcuts.push_back({category,i,x,y});break;}
        }
    }catch(const std::exception&){}
}
static void keybindSectionTitle(const char* text){
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
}
// One section for the whole module-keybind flow, like Gatyo's on-screen
// buttons: the quick commands list on top, then the floating HUD buttons
// that toggle modules or send those commands (and the hold-to-fly actions).
static void keybindSettings(){
    astral_desc("One-tap HUD buttons for modules and quick commands.");
    keybindSectionTitle("Quick commands");
    astral_quick_commands::ui();
    ImGui::Separator();
    keybindSectionTitle("On-screen buttons");
    loadShortcuts();static int category=1,pick=0;const char* names[]={"Movement","Combat","Building","Unused","Visuals","Unused","Other","Actions","Quick commands"};
    if(ImGui::Combo("Category##shortcut",&category,names,IM_ARRAYSIZE(names)))pick=0;
    astral_desc("What the button acts on.");
    if(category==8){
        auto commands=astral_quick_commands::commandList();
        if(commands.empty()){ImGui::TextDisabled("No quick commands saved yet.");}
        else{pick=std::clamp(pick,0,(int)commands.size()-1);
            if(ImGui::BeginCombo("Command##shortcut",commands[pick].c_str())){
                for(int i=0;i<(int)commands.size();i++)if(ImGui::Selectable(commands[i].c_str(),pick==i))pick=i;
                ImGui::EndCombo();}
            astral_desc("Which quick command the button sends.");
            if(shortcuts.size()<12 && ImGui::Button("Add button")){
                astral_desc("Add the button to your HUD.");
                shortcuts.push_back({kShortcutCommand,0,screenWidth*.72f,screenHeight*.20f+float(shortcuts.size()%8)*55.f,commands[pick]});saveShortcuts();}
        }
    } else {
        int actualCategory=category==7?99:category;int count=0;auto modules=shortcutList(actualCategory,count);
        if(modules && count){pick=std::clamp(pick,0,count-1);if(ImGui::BeginCombo("Module##shortcut",modules[pick].name)){
            for(int i=0;i<count;i++)if(shortcutSupported(modules[i]) && ImGui::Selectable(modules[i].name,pick==i))pick=i;
            ImGui::EndCombo();}
            astral_desc("Which module the button toggles.");
            if(shortcutSupported(modules[pick]) && shortcuts.size()<12 && ImGui::Button("Add button")){
                astral_desc("Add the button to your HUD.");
                shortcuts.push_back({actualCategory,pick,screenWidth*.72f,screenHeight*.20f+float(shortcuts.size()%8)*55.f});saveShortcuts();}
        }
    }
    if(ImGui::Checkbox("Lock shortcut positions",&shortcutLock))saveShortcuts();
    astral_desc("Freeze button positions; dragging is off.");
    if(ImGui::SliderFloat("Shortcut scale",&shortcutScale,.6f,2.f,"%.2fx"))saveShortcuts();
    astral_desc("Size of the shortcut buttons.");
    if(ImGui::SliderFloat("Shortcut opacity",&shortcutOpacity,.2f,1.f,"%.2f"))saveShortcuts();
    astral_desc("Opacity of the shortcut buttons.");
    ImGui::TextWrapped("Tap a button to toggle a module or send a quick command. Drag it to move, or lock positions. Buttons appear only on the game HUD.");
    int remove=-1;for(size_t i=0;i<shortcuts.size();++i){
        std::string label;
        if(shortcuts[i].category==kShortcutCommand)label=shortcuts[i].payload;
        else{int n=0;auto* items=shortcutList(shortcuts[i].category,n);if(!items || shortcuts[i].index<0 || shortcuts[i].index>=n)continue;label=items[shortcuts[i].index].name;}
        ImGui::PushID(int(i));if(ImGui::Button("Remove"))remove=int(i);ImGui::SameLine();ImGui::TextUnformatted(label.c_str());ImGui::PopID();}
    if(remove>=0){shortcuts.erase(shortcuts.begin()+remove);saveShortcuts();}
}
static std::string getShortcutRects(){std::lock_guard<std::mutex> lock(shortcutRectsMutex);return shortcutRects;}
static void drawShortcuts(){
    loadShortcuts();std::string rects;bool holdUp=false,holdDown=false;
    if(!panic && inHudScreen && screenWidth>0 && screenHeight>0){
        if(ImGui::IsMouseClicked(ImGuiMouseButton_Left))shortcutDragged=false;
        auto& io=ImGui::GetIO();
        for(size_t i=0;i<shortcuts.size();i++){
            auto& b=shortcuts[i];
            Module* m=nullptr;
            if(b.category!=kShortcutCommand){int count=0;auto* modules=shortcutList(b.category,count);if(!modules||b.index<0||b.index>=count)continue;m=&modules[b.index];}
            const std::string label=m?std::string(m->name):b.payload;
            if(label.empty())continue;
            float h=std::max(36.f,52.f*scaleGlobal*shortcutScale),w=std::max(h*1.4f,ImGui::CalcTextSize(label.c_str()).x+24.f*scaleGlobal*shortcutScale);
            w=std::min(w,float(screenWidth));h=std::min(h,float(screenHeight));b.x=std::clamp(b.x,0.f,float(screenWidth)-w);b.y=std::clamp(b.y,0.f,float(screenHeight)-h);
            ImVec2 pos(b.x,b.y);char title[32];snprintf(title,sizeof(title),"##shortcut_%d",int(i));
            ImGui::SetNextWindowPos(pos,ImGuiCond_Always);ImGui::SetNextWindowSize(ImVec2(w,h),ImGuiCond_Always);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));
            auto flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoNav|ImGuiWindowFlags_NoFocusOnAppearing;
            if(ImGui::Begin(title,nullptr,flags)){
                ImGui::InvisibleButton("##tap",ImVec2(w,h));bool held=ImGui::IsItemActive();
                if(held && !shortcutLock && ImGui::IsMouseDragging(ImGuiMouseButton_Left,std::max(10.f,14.f*scaleGlobal))){shortcutDragged=true;b.x+=io.MouseDelta.x;b.y+=io.MouseDelta.y;}
                bool action=m && (m->settings==SHORTCUT_UP || m->settings==SHORTCUT_DOWN);
                if(ImGui::IsItemDeactivated()){if(shortcutDragged)saveShortcuts();else if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)){
                    if(m){if(!action)shortcutToggle(*m);}else astral_quick_commands::send(b.payload);}}
                if(action && held && !shortcutDragged){if(m->settings==SHORTCUT_UP)holdUp=true;else holdDown=true;}
                bool on=m ? (action ? held && !shortcutDragged : shortcutState(*m)) : (held && !shortcutDragged);ImDrawList* dl=ImGui::GetWindowDrawList();ImVec2 end(pos.x+w,pos.y+h);
                dl->AddRectFilled(pos,end,ImGui::GetColorU32(ImVec4(on?.31f:.09f,on?.22f:.09f,on?.52f:.12f,shortcutOpacity)),4);
                dl->AddRect(pos,end,IM_COL32(190,160,230,220),4);auto sz=ImGui::CalcTextSize(label.c_str());dl->AddText(ImVec2(pos.x+(w-sz.x)*.5f,pos.y+(h-sz.y)*.5f),IM_COL32_WHITE,label.c_str());
            }ImGui::End();ImGui::PopStyleVar();
            char entry[80];snprintf(entry,sizeof(entry),"%s%d|%d|%d|%d",rects.empty()?"":";",int(pos.x),int(pos.y),int(w),int(h));rects+=entry;
        }
    }
    astral_bypass_fly::g_flyHoldUp.store(holdUp);astral_bypass_fly::g_flyHoldDown.store(holdDown);
    std::lock_guard<std::mutex> guard(shortcutRectsMutex);shortcutRects=rects;
}
static void row(int category) {
    int count = 0; Module* modules = list(category, count);
    if (!modules) return;
    ImGui::BeginChild("##module-row", ImVec2(0, ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ScrollbarSize + 4), false, ImGuiWindowFlags_HorizontalScrollbar);
    for (int i = 0; i < count; ++i) {
        if (i) ImGui::SameLine(); ImGui::PushID(i);
        if (ImGui::Selectable(modules[i].name, selected[category] == i, 0, ImVec2(ImGui::CalcTextSize(modules[i].name).x + ImGui::GetStyle().FramePadding.x * 2, ImGui::GetFrameHeight()))) selected[category] = i;
        ImGui::PopID();
    }
    ImGui::EndChild();
}
static void auraSettings(bool mob) {
    if (mob) {
        ImGui::SliderFloat("Mob range", &mobAuraRange, 1, 10, "%.1f");
        astral_desc("Max distance to mobs.");
        if (!useGeyserCooldown) ImGui::SliderInt("Mob delay", &maxMobAuraTick, 1, 150);
        if (!useGeyserCooldown) astral_desc("Ticks between mob swings.");
    } else {
        if (ImGui::SliderFloat("Kill range", &killRange, 1, 10, "%.1f") && killRange > rotationsRange) rotationsRange = killRange;
        astral_desc("Max distance to players.");
        ImGui::SliderFloat("Rotation range", &rotationsRange, 1, 100, "%.1f");
        astral_desc("How far rotations still lock on.");
        if (rotationsRange < killRange) rotationsRange = killRange;
        if (!useGeyserCooldown) ImGui::SliderInt("Kill delay", &maxKillTick, 1, 150);
        if (!useGeyserCooldown) astral_desc("Ticks between player swings.");
    }
    ImGui::Checkbox("Use Geyser cooldown", &useGeyserCooldown);
    astral_desc("Match Geyser's real attack cooldown instead of a flat delay.");
    // Both branches draw the same control; one line of explanation covers it.
    if (!useGeyserCooldown && (mob || !emulateNativeAttack)) ImGui::Combo("Aura type", &auraType, AuraType, IM_ARRAYSIZE(AuraType));
    else { ImGui::Combo("Aura type", &auraType, AuraTypeGeyser, IM_ARRAYSIZE(AuraTypeGeyser)); if (auraType == 2) auraType = 1; }
    astral_desc("How swings are performed (packet, raycast, Geyser modes).");
    ImGui::Checkbox("Swing", &swing);
    astral_desc("Play the swing animation.");
    if (mob || !emulateNativeAttack) {
        ImGui::Checkbox("Rotations", &rotations); ImGui::Checkbox("Target Lock", &targetLock);
        astral_desc("Rotations turns the aura; Target Lock keeps aiming at the same player.");
        ImGui::TextDisabled("Shared with KillAura and MobAura");
    } else ImGui::TextWrapped("Native attack forces rotations and target lock on.");
    ImGui::Checkbox("Hurt Check", &hurtCheck);
    astral_desc("Skip swinging while mid-swing.");
    if (!mob) ImGui::Checkbox("Simulate Native Attack", &emulateNativeAttack);
    if (!mob) astral_desc("Pretend your own hit instead of packets.");
    if (mob && ImGui::CollapsingHeader("Excluded mobs")) {
        ImGui::TextWrapped("Checked mobs are not attacked.");
        struct Filter { const char* name; bool* value; };
        Filter filters[] = {
            {"Horses",&noHorses},{"Villagers",&noVillagers},{"Snow golems",&noSnowMan},
            {"Iron golems",&noIronGolem},{"Donkeys",&noDonkeys},{"Allays",&noAllays},
            {"Armadillos",&noArmadillos},{"Axolotls",&noAxolotls},{"Bats",&noBats},
            {"Bees",&noBees},{"Camels",&noCamels},{"Cats",&noCats},
            {"Chickens",&noChickens},{"Cod",&noCods},{"Copper golems",&noCopperGolems},
            {"Cows",&noCows},{"Dolphins",&noDolphins},{"Foxes",&noFoxes},
            {"Frogs",&noFrogs},{"Glow squids",&noGlowSquids},{"Goats",&noGoats},
            {"Happy ghasts",&noHappyGhasts},{"Llamas",&noLlamas},{"Ocelots",&noOcelots},
            {"Pandas",&noPandas},{"Parrots",&noParrots},{"Pigs",&noPigs},
            {"Piglins",&noPiglins},{"Pufferfish",&noPufferfishes},{"Rabbits",&noRabbits},
            {"Salmon",&noSalmons},{"Sheep",&noSheeps},{"Sniffers",&noSniffers},
            {"Squid",&noSquids},{"Striders",&noStriders},{"Tadpoles",&noTadpoles},
            {"Tropical fish",&noTropicalfishes},{"Turtles",&noTurtles},{"Wandering traders",&noWanderingtraders},
            {"Wolves",&noWolfs},{"Zombie piglins",&noZombiepiglins},{"Zombie villagers",&noZombievillagers}
        };
        for (auto& filter : filters) ImGui::Checkbox(filter.name, filter.value);
    }
}
// Relocated upstream panels (the old switch menu is gone). Kept functional and
// reachable from the "Other" category.
static void hotkeySettings() {
    astral_desc("Assign actions to hardware buttons / keycodes.");
    ImGui::BeginChild("##hotkeys-panel", ImVec2(0, 0), true);
    ImGui::PushItemWidth(calcResX * 175 * astralGuiScale);
    ImGui::Text("Replace Android Buttons:");
    ImGui::Combo("KEYCODE_VOLUME_UP", &hotkeyVolumeUp, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_VOLUME_DOWN", &hotkeyVolumeDown, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_VOLUME_BACK", &hotkeyBack, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Separator();
    ImGui::Text("Replace Physical Keyboard Buttons:");
    ImGui::Combo("KEYCODE_A", &hotkey_A, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_B", &hotkey_B, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_C", &hotkey_C, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_D", &hotkey_D, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_E", &hotkey_E, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_F", &hotkey_F, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_G", &hotkey_G, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_H", &hotkey_H, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_I", &hotkey_I, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_J", &hotkey_J, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_K", &hotkey_K, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_L", &hotkey_L, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_M", &hotkey_M, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_N", &hotkey_N, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_O", &hotkey_O, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_P", &hotkey_P, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_Q", &hotkey_Q, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_R", &hotkey_R, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_S", &hotkey_S, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_T", &hotkey_T, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_U", &hotkey_U, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_V", &hotkey_V, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_W", &hotkey_W, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_X", &hotkey_X, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_Y", &hotkey_Y, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_Z", &hotkey_Z, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_NUMPAD_0", &hotkey_numpad_0, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_NUMPAD_1", &hotkey_numpad_1, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_NUMPAD_2", &hotkey_numpad_2, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_NUMPAD_3", &hotkey_numpad_3, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_NUMPAD_4", &hotkey_numpad_4, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_NUMPAD_5", &hotkey_numpad_5, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_NUMPAD_6", &hotkey_numpad_6, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_NUMPAD_7", &hotkey_numpad_7, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_NUMPAD_8", &hotkey_numpad_8, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::Combo("KEYCODE_NUMPAD_9", &hotkey_numpad_9, Hotkeys, IM_ARRAYSIZE(Hotkeys));
    ImGui::PopItemWidth();
    ImGui::EndChild();
}
static void playerListSettings() {
    ImGui::BeginChild("##player-list-panel", ImVec2(0, 0), true);
    if (ImGui::BeginTabBar("Tab3")) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 1, 0, 1));
        if (ImGui::BeginTabItem("All")) {
            ImGui::BeginChild("##players-all", ImVec2(0, 0), true);
            if (!nearPlayerList.empty()) insertionSortPlayers(nearPlayerList);
            for (PlayerStruct player : nearPlayerList) {
                if (player.isBot) continue;
                if (player.isProtected) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0, 0, 1));
                else if (player.isFriend) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 1, 1, 1));
                else ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 1, 0, 1));
                ImGui::PushID(player.nickname.c_str());
                ImGuiColoredText(player.nameTag);
                if (!player.isFriend) {
                    ImGui::SameLine();
                    if (ImGui::Button("Add Friend")) friendList.push_back(player.nickname);
                    ImGui::SameLine();
                    if (ImGui::Button("Add Bot")) botList.push_back(player.nickname);
                }
                ImGui::Separator();
                ImGui::PopID();
                ImGui::PopStyleColor();
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        ImGui::PopStyleColor();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 1, 1, 1));
        if (ImGui::BeginTabItem("Friends")) {
            ImGui::BeginChild("##friends-panel", ImVec2(0, 0), true);
            for (std::string player : friendList) {
                ImGui::PushID(player.c_str());
                ImGuiColoredText(player);
                ImGui::SameLine();
                if (ImGui::Button("Remove Friend")) {
                    friendList.erase(std::remove(friendList.begin(), friendList.end(), player), friendList.end());
                }
                ImGui::Separator();
                ImGui::PopID();
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        ImGui::PopStyleColor();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 0, 1));
        if (ImGui::BeginTabItem("Bots")) {
            ImGui::BeginChild("##bots-panel", ImVec2(0, 0), true);
            for (std::string bot : botList) {
                ImGui::PushID(bot.c_str());
                ImGuiColoredText(bot);
                ImGui::SameLine();
                if (ImGui::Button("Remove Bot")) {
                    botList.erase(std::remove(botList.begin(), botList.end(), bot), botList.end());
                }
                ImGui::Separator();
                ImGui::PopID();
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        ImGui::PopStyleColor();
        ImGui::EndTabBar();
    }
    ImGui::EndChild();
}
static void infoSettings() {
    astral_desc("About this client.");
    ImGui::Text("Astral | Minecraft 1.21.111");
    ImGui::TextWrapped("Based on E-Client source code by ZEFF.");
    ImGui::Separator();
    ImGui::SliderFloat("GUI scale", &astralGuiScale, 0.70f, 1.40f, "%.2fx");
    astral_desc("Panel size multiplier (this session).");
    if (ImGui::Button("Reset GUI scale")) astralGuiScale = 1.0f;
    astral_desc("Back to 1.00x.");
    ImGui::TextWrapped("Scale lasts for this session.");
}
// titleColor defaults to the stock Astral violet; the panel passes the live accent.
static void settingsPanel(const Module& m, ImVec4 titleColor = ImVec4(0.72f, 0.42f, 1.00f, 1.0f)) {
    ImGui::PushStyleColor(ImGuiCol_Text, titleColor);
    ImGui::TextUnformatted(m.name);
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, 2.0f * scaleGlobal));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, 4.0f * scaleGlobal));
    if (m.settings == KEYBINDS) keybindSettings();
    else if (m.settings == SCHEMATIC_PREVIEW) astral_preview::settings();
    else if (m.settings == FLY2) astral_fly2_adapter::draw();
    else if (m.settings == BYPASS_FLY) astral_bypass_fly::ui();
    else if (m.settings == GATYO_FLY) astral_bypass_fly::ui();
    else if (m.settings == NO_RENDER) astral_norender::ui();
    else if (m.settings == ITEM_COUNTER) astral_item_counter::ui();
    else if (m.settings == CHAT_MODULE) astral_chat::ui();
    else if (m.settings == POP_COUNTER) astral_pop::ui();
    else if (m.settings == POP_SOUND) {
        const char* kSounds[] = {"None", "poof", "lolz", "totem_pop", "use_totem"};
        ImGui::TextWrapped("Plays your chosen sounds instead of the vanilla ones while the module is on. Sounds are embedded in the library and played natively (AAudio); the vanilla totem pop is suppressed, everything else is left untouched.");
        ImGui::Combo("Totem pop sound", &popSoundTotem, kSounds, IM_ARRAYSIZE(kSounds));
        astral_desc("Which sound plays when a totem pops (None to keep vanilla).");
        if (ImGui::Button("Preview totem sound")) astral_custom_sounds::PreviewTotem();
        astral_desc("Play it right now.");
        ImGui::Combo("Crystal sound", &popSoundCrystals, kSounds, IM_ARRAYSIZE(kSounds));
        astral_desc("Which sound plays when a crystal you attacked explodes (None to mute).");
        if (ImGui::Button("Preview crystal sound")) astral_custom_sounds::PreviewCrystals();
        astral_desc("Play it right now.");
        ImGui::Combo("Hit sound", &popSoundHit, kSounds, IM_ARRAYSIZE(kSounds));
        astral_desc("Which sound plays when your attacked target gets hurt (None to mute).");
        if (ImGui::Button("Preview hit sound")) astral_custom_sounds::PreviewHit();
        astral_desc("Play it right now.");
        ImGui::Combo("Kill sound", &popSoundKill, kSounds, IM_ARRAYSIZE(kSounds));
        astral_desc("Which sound plays when your attacked target dies (None to mute).");
        if (ImGui::Button("Preview kill sound")) astral_custom_sounds::PreviewKill();
        astral_desc("Play it right now.");
    }
    else if (m.settings == GATYO_AURA) astral_gatyo_aura::ui();
    else if (m.settings == WIHK_AURA) astral_wihk_aura::ui();
    else if (m.settings == HOTKEYS) hotkeySettings();
    else if (m.settings == PLAYER_LIST) playerListSettings();
    else if (m.settings == INFO) infoSettings();
    else if ((m.settings == SPEED || m.settings == WATER || m.settings == LAVA || m.settings == JUMP || m.settings == GRAVITY) && isLANGame) {
        ImGui::TextWrapped("Unavailable in LAN games.");
    } else if (m.settings == FOG) {
        ImGui::Combo("Fog mode", &fogState, FogStatement, IM_ARRAYSIZE(FogStatement));
        astral_desc("Off, fog visuals only, or fog removed.");
    } else if (m.settings == FONT) {
        ImGui::SliderInt("Font size", &fontSize, 0, 10);
        astral_desc("Overlay font scale step.");
    } else if (m.settings == LAN) {
        ImGui::DragInt("Host max players", &myMaxPlayers, 0.05f, 1, 1000);
        astral_desc("Max players your world will show to friends.");
        ImGui::TextWrapped("Re-enter the world to apply.");
    } else if (m.settings == CONFIG) {
        const std::string path = oxorany("/sdcard/Download/Astral.json");
        ImGui::TextWrapped("Config: /sdcard/Download/Astral.json");
        if (ImGui::Button("Load")) {
            std::ifstream file(path);
            if (file.good()) { loadConfig(path); onFunctionSound = true; AddNotification(oxorany("Config Loaded"), 6.0f, ImVec4(0.70f, 0.00f, 1.00f, 0.75f)); }
            else { errorFunctionSound = true; AddNotification(oxorany("Config not found"), 6.0f, ImVec4(1.0f, 0.2f, 0.2f, 0.75f)); }
        }
        ImGui::SameLine();
        if (ImGui::Button("Save")) { saveConfig(path); onFunctionSound = true; AddNotification(oxorany("Config Saved"), 6.0f, ImVec4(0.70f, 0.00f, 1.00f, 0.75f)); }
    } else if (m.settings == SPEED || m.settings == WATER || m.settings == LAVA) {
        int* v = m.settings == SPEED ? &speedValue : m.settings == WATER ? &waterSpeedValue : &lavaSpeedValue;
        bool active = *v != 1;
        if (ImGui::Button(active ? "Disable" : "Enable")) *v = active ? 1 : 2;
        ImGui::SameLine(); ImGui::TextUnformatted(active ? "Enabled" : "Disabled");
        ImGui::SliderInt("Multiplier", v, 1, 50);
        astral_desc("Speed multiplier in water/lava/land.");
    } else if (m.settings == JUMP) {
        bool active = jumpValue != 1.0f;
        if (ImGui::Button(active ? "Disable" : "Enable")) jumpValue = active ? 1.0f : 2.0f;
        ImGui::SameLine(); ImGui::TextUnformatted(active ? "Enabled" : "Disabled");
        ImGui::SliderFloat("Multiplier", &jumpValue, 1, 50, "%.1f");
        astral_desc("Jump boost multiplier.");
    } else if (m.settings == GRAVITY) {
        bool active = gravityValue != -0.08f;
        if (ImGui::Button(active ? "Disable" : "Enable")) gravityValue = active ? -0.08f : 0.0f;
        ImGui::SameLine(); ImGui::TextUnformatted(active ? "Enabled" : "Disabled");
        ImGui::SliderFloat("Gravity", &gravityValue, -0.08f, 0.08f, "%.2f");
        astral_desc("Downward pull. 0.00 floats.");
    } else if (m.settings == CHAMS) {
        bool active = chamsint != 0;
        if (ImGui::Button(active ? "Disable" : "Enable")) chamsint = active ? 0 : 1;
        ImGui::SameLine(); ImGui::TextUnformatted(active ? "Enabled" : "Disabled");
        ImGui::Combo("Mode", &chamsint, Chams, IM_ARRAYSIZE(Chams));
        astral_desc("Which chams style to draw through walls.");
        if (chamsint > 1) { ImGui::ColorEdit3("Visible color", (float*)&visibleColor); ImGui::Checkbox("Rainbow", &enableRainbow); }
        if (chamsint > 1) astral_desc("Color for visible entities; Rainbow animates it.");
        if (chamsint == 6 || chamsint == 7) { ImGui::ColorEdit3("Wall color", (float*)&inWallColor); ImGui::Checkbox("Wall rainbow", &enableRainbowWall); }
        if (chamsint == 6 || chamsint == 7) astral_desc("Color for entities behind walls; Rainbow animates it.");
    } else {
        bool active = *m.toggle;
        if (ImGui::Button(active ? "Disable" : "Enable")) {
            *m.toggle = !active;
            if (m.settings == XRAY) rebuildChunkGeometry = true;
            if (m.toggle == &antiBlind && *m.toggle && fogState == 0) fogState = 1;
        }
        ImGui::SameLine(); ImGui::TextUnformatted(active ? "Enabled" : "Disabled");
        switch (m.settings) {
        case SCREEN_TINT: ImGui::ColorEdit4("Tint color", astralScreenTintColor, ImGuiColorEditFlags_AlphaBar);
            astral_desc("Screen tint drawn over the game."); break;
        case DAMAGE_INDICATORS:
            ImGui::SliderFloat("Number size", &astralDmgSize, 0.5f, 2.5f, "%.2fx");
            astral_desc("Size of the damage numbers.");
            ImGui::SliderFloat("Duration", &astralDmgDuration, 0.3f, 4.0f, "%.1fs");
            astral_desc("How long the numbers stay.");
            ImGui::Combo("Color", &astralDmgColorMode, "Classic\0Palette\0Custom\0");
            astral_desc("Red/green, palette, or your own color.");
            if (astralDmgColorMode == 2) ImGui::ColorEdit3("Custom color", astralDmgColor);
            if (astralDmgColorMode == 2) astral_desc("Your custom damage number color.");
            ImGui::TextWrapped("Damage shows red numbers, healing shows green +n."); break;
        case PEARL_TRACKER:
            ImGui::Checkbox("Predict landing spot", &astralPearlPredict);
            ImGui::SameLine();
            ImGui::Checkbox("Show thrower", &astralPearlOwner);
            astral_desc("Predict draws the landing spot; Show thrower labels who threw it.");
            ImGui::ColorEdit3("Pearl color", astralPearlColor);
            astral_desc("Pearl marker color."); break;
        case LOG_SPOT:
            ImGui::Checkbox("Announce in chat", &astralLogSpotNotify);
            astral_desc("Announce the spot in chat.");
            ImGui::ColorEdit3("Marker color", astralLogSpotColor);
            astral_desc("Color of the logout marker.");
            ImGui::SliderInt("Keep for (minutes)", &astralLogSpotMinutes, 1, 60);
            astral_desc("Minutes the marker stays on the map."); break;
        case HOLE_ESP:
            ImGui::Checkbox("Fill", &astralHoleEspFill);
            astral_desc("Fill the hole area.");
            ImGui::SameLine();
            ImGui::Checkbox("Outline", &astralHoleEspOutline);
            astral_desc("Draw the hole outline.");
            ImGui::SliderInt("Horizontal radius", &astralHoleEspRadiusH, 3, 12);
            astral_desc("Scan width around you.");
            ImGui::SliderInt("Vertical radius", &astralHoleEspRadiusV, 2, 10);
            astral_desc("Scan height around you.");
            ImGui::SliderInt("Render distance", &astralHoleEspDistance, 8, 64);
            astral_desc("Max distance holes are drawn at.");
            ImGui::SliderFloat("Box height", &astralHoleEspHeight, 0.25f, 1.0f, "%.2f");
            astral_desc("Height of the marker box.");
            ImGui::SliderFloat("Opacity", &astralHoleEspOpacity, 0.05f, 1.0f, "%.2f");
            astral_desc("Marker opacity.");
            ImGui::ColorEdit3("Bedrock holes", astralHoleBedrockColor);
            astral_desc("Color for fully-bedrock holes.");
            ImGui::ColorEdit3("Obsidian holes", astralHoleObsidianColor);
            astral_desc("Color for fully-obsidian holes.");
            ImGui::ColorEdit3("Mixed holes", astralHoleMixedColor);
            astral_desc("Color for mixed holes.");
            ImGui::TextWrapped("Marks safe holes at your height. Fully bedrock holes are green, fully obsidian are red, mixed are yellow."); break;
        case ALL_ESP: {
            ImGui::Combo("Mode", &astralAllEspMode, "Box + tracer\0Tracer only\0Box only\0");
            astral_desc("How marked blocks are drawn.");
            ImGui::SliderInt("Radius", &astralAllEspRadius, 16, 96);
            astral_desc("Scan radius around you.");
            ImGui::SliderInt("Vertical range", &astralAllEspYRange, 8, 64);
            astral_desc("Vertical scan range.");
            ImGui::SliderInt("Scan budget", &astralAllEspBudget, 1024, 16384);
            astral_desc("Blocks scanned per frame.");
            ImGui::SliderInt("Max boxes", &astralAllEspMaxBoxes, 50, 1000);
            astral_desc("Max markers drawn at once.");
            ImGui::SliderFloat("Fill opacity", &astralAllEspOpacity, 0.05f, 1.0f, "%.2f");
            astral_desc("Marker fill opacity.");
            astral_desc("Which entity types to mark.");
            ImGui::TextUnformatted("Entities:");
            ImGui::Checkbox("Players", &astralAllEspPlayers);
            ImGui::SameLine();
            ImGui::Checkbox("Mobs", &astralAllEspMobs);
            ImGui::SameLine();
            ImGui::Checkbox("Items", &astralAllEspItems);
            ImGui::Checkbox("XP orbs", &astralAllEspXp);
            ImGui::SameLine();
            ImGui::Checkbox("Crystals", &astralAllEspCrystals);
            ImGui::SameLine();
            ImGui::Checkbox("TNT", &astralAllEspTnt);
            ImGui::Checkbox("Boats", &astralAllEspBoats);
            ImGui::SameLine();
            ImGui::Checkbox("Minecarts", &astralAllEspMinecarts);
            ImGui::Separator();
            ImGui::TextUnformatted("Blocks to mark:");
            static char filterBuf[64] = {};
            ImGui::InputText("Search", filterBuf, sizeof(filterBuf));
            astral_desc("Filter the block list by name.");
            std::string filter(filterBuf);
            for (char& c : filter) c = (char)tolower((unsigned char)c);
            for (int cat = 0; cat < astral_world_render::AE_CATEGORIES; cat++) {
                ImGui::PushID(cat);
                if (ImGui::TreeNode(astral_world_render::kAllEspCategoryNames[cat])) {
                    for (int i = 0; i < astral_world_render::kAllEspRuleCount; i++) {
                        const astral_world_render::AllEspRule& rule = astral_world_render::kAllEspRules[i];
                        if (rule.category != cat) continue;
                        if (!filter.empty()) {
                            std::string label(rule.label), id(rule.id);
                            for (char& c : label) c = (char)tolower((unsigned char)c);
                            for (char& c : id) c = (char)tolower((unsigned char)c);
                            if (label.find(filter) == std::string::npos && id.find(filter) == std::string::npos) continue;
                        }
                        bool checked = std::find(astralAllEspSelected.begin(), astralAllEspSelected.end(), rule.id) != astralAllEspSelected.end();
                        if (ImGui::Checkbox(rule.label, &checked)) {
                            if (checked) {
                                astralAllEspSelected.push_back(rule.id);
                            } else {
                                astralAllEspSelected.erase(std::remove(astralAllEspSelected.begin(), astralAllEspSelected.end(), rule.id), astralAllEspSelected.end());
                            }
                        }
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            ImGui::Text("%d block types marked, %d blocks in range", (int)astralAllEspSelected.size(), astral_world_render::allEspFoundCount());
            static char customBuf[128] = {};
            static bool customInit = false;
            if (!customInit) { snprintf(customBuf, sizeof(customBuf), "%s", astralAllEspCustom.c_str()); customInit = true; }
            if (ImGui::InputText("Custom blocks", customBuf, sizeof(customBuf))) astralAllEspCustom = customBuf;
            astral_desc("Extra block ids to mark, comma separated.");
            ImGui::TextWrapped("Comma-separated ids matched inside block names, e.g. 'dark oak, sign'.");
            break; }
        case CUSTOM_TEXT: {
            static char textBuf[128] = {};
            static bool textInit = false;
            if (!textInit) { snprintf(textBuf, sizeof(textBuf), "%s", astralCustomTextValue.c_str()); textInit = true; }
            if (ImGui::InputText("Text", textBuf, sizeof(textBuf))) astralCustomTextValue = textBuf;
            astral_desc("The text drawn on screen.");
            ImGui::SliderFloat("Size", &astralCustomTextSize, 0.5f, 3.0f, "%.2fx");
            astral_desc("Text size.");
            break; }
        case HUD_IMAGE:
            ImGui::SliderFloat("Scale", &astralHudImageScale, 0.1f, 4.0f, "%.2fx");
            astral_desc("Overlay image scale.");
            ImGui::SliderFloat("Opacity", &astralHudImageOpacity, 0.05f, 1.0f, "%.2f");
            astral_desc("Overlay image opacity.");
            if (ImGui::Button("Reload image")) astral_world_render::loadHudImage();
            ImGui::SameLine();
            ImGui::TextUnformatted(astral_world_render::hudImageLoaded() ? "Loaded" : "No image found");
            ImGui::TextWrapped("Drop hud.png or hud.jpg into the Astral xal folder. Anchored top-right."); break;
        case UI_BG_IMAGE:
            ImGui::SliderFloat("Opacity", &astralUiBgImageOpacity, 0.05f, 1.0f, "%.2f");
            astral_desc("Menu background image opacity.");
            ImGui::TextWrapped("Drop menu_bg.png or menu_bg.jpg into the Astral xal folder. Drawn behind the Astral panel."); break;
        case AURA: auraSettings(false); break;
        case MOBAURA: auraSettings(true); break;
        case HITBOX: ImGui::SliderFloat("Size", &hitBoxValue, 0.6f, 10.0f, "%.1f");
            astral_desc("Hitbox scale."); break;
        case AUTOCLICK: ImGui::SliderInt("Delay", &maxAutoClickTick, 1, 150);
            astral_desc("Ticks between autoclicks."); break;
        case FOV: ImGui::SliderFloat("FOV", &fov, astralCustomFov ? -180.0f : -90.0f, astralCustomFov ? 180.0f : 90.0f, "%.0f");
            astral_desc("Field of view override."); break;
        case WATERMARK:
            ImGui::Checkbox("Show FPS", &astralWmFps); ImGui::Checkbox("Show TPS", &astralWmTps);
            astral_desc("FPS/TPS in the watermark.");
            ImGui::Checkbox("Show coordinates", &astralWmCoords);
            astral_desc("Your coordinates in the watermark."); break;
        case TARGET_HUD:
            ImGui::Checkbox("Marker above the target", &astralTargetHudFollow);
            astral_desc("Arrow/marker drawn above the target.");
            ImGui::Checkbox("Compare health", &astralTargetHudCompare);
            astral_desc("Show your health vs the target's.");
            ImGui::Checkbox("Target totems and pops", &astralTargetHudTotems);
            astral_desc("Show the target's totems/pops.");
            ImGui::TextWrapped("Shows the nearest attackable player in range with health and distance."); break;
        case INFO_PANEL:
            ImGui::Checkbox("Speed (m/s)", &astralInfoBps); ImGui::Checkbox("Movement direction", &astralInfoDirection);
            astral_desc("Your horizontal speed and heading."); break;
        case WAYPOINTS: {
            ImGui::Checkbox("Show waypoint distance", &astralWaypointDistance);
            astral_desc("Distance next to each waypoint.");
            if (ImGui::Button("Add waypoint at my position")) astral_hud_extras::addWaypoint();
            ImGui::SameLine();
            if (ImGui::Button("Clear all")) astral_hud_extras::clearWaypoints();
            auto& list = astral_hud_extras::waypoints();
            for (size_t i = 0; i < list.size(); ++i) {
                ImGui::PushID((int)i);
                char buf[128];
                snprintf(buf, sizeof(buf), "%s   %.1f, %.1f, %.1f", list[i].name.c_str(), list[i].x, list[i].y, list[i].z);
                ImGui::BulletText("%s", buf);
                ImGui::SameLine();
                if (ImGui::SmallButton("Remove")) astral_hud_extras::removeWaypoint(i);
                ImGui::PopID();
            }
            break;
        }
        case POSITION: ImGui::SliderFloat("X", &offsetTextPosX,-1500,1500,"%.0f"); ImGui::SliderFloat("Y", &offsetTextPosY,-1000,1000,"%.0f");
            astral_desc("HUD anchor offset."); break;
        case PLAYERS: ImGui::SliderFloat("X", &offsetTextPlayerNearPosX,-1500,1500,"%.0f"); ImGui::SliderFloat("Y", &offsetTextPlayerNearPosY,-1000,1000,"%.0f");
            astral_desc("Players list anchor offset."); break;
        case ESP: ImGui::Checkbox("Box",&espBox); ImGui::Checkbox("Line",&espLine); ImGui::Checkbox("Distance",&espDistance); ImGui::Checkbox("Nametag",&espNametag); ImGui::Checkbox("Health",&espHealth); ImGui::Checkbox("Platform",&espPlatform);
            astral_desc("Box/outline, tracer, distance, nametag, HP bar, platform pillar."); break;
        case XRAY: {
            ImGui::Checkbox("Xray Caves", &xrayCaves);
            ImGui::Checkbox("Xray Camera (Third Person)", &xrayCam);
            astral_desc("Caves only shows cave ores; Camera pulls the camera out in third person.");
            struct Filter { const char* name; bool* value; };
            Filter filters[] = {{"Diamond",&xrayDiamond},{"Iron",&xrayIron},{"Gold",&xrayGold},
                {"Coal",&xrayCoal},{"Copper",&xrayCopper},{"Lapis",&xrayLapis},{"Emerald",&xrayEmerald},
                {"Redstone",&xrayRedstone},{"Amethyst",&xrayAmethyst},{"Netherite",&xrayNetherite},
                {"Quartz",&xrayQuartz},{"Obsidian",&xrayObsidian},{"Barrel",&xrayBarrel}};
            astral_desc("Which ores glow visible through stone.");
            ImGui::TextUnformatted("Visible ores and blocks:");
            for (auto& filter : filters) if (ImGui::Checkbox(filter.name, filter.value) && *filter.value) rebuildChunkGeometry = true;
            break;
        }
        default: ImGui::TextUnformatted("No additional settings."); break;
        }
    }
}
static bool page(int category) {
    int count = 0; Module* modules = list(category, count);
    if (!modules || selected[category] < 0 || selected[category] >= count) return false;
    Module& m = modules[selected[category]];
    ImGui::BeginChild("##module-settings", ImVec2(0,0), false);
    settingsPanel(m);
    ImGui::EndChild();
    return true;
}
}
