#pragma once
// Special-edition glue for the Melody PC port.
//
// Owns the ported Melody module instances, dispatches this tree's hook sites
// into them (the call sites are inserted by tools/prepare-special-edition.py),
// renders the "Melody" menu page, and hosts the silent-rotation packet writer
// for the ported Killaura.
//
// INCLUDED FROM main.cpp ONLY, after gatyo_bypass_fly.h / fly2_adapter.h /
// gatyo_aura.h / module_menu.h / auto_use.h / gatyo_combat.h (when the combat
// lab is enabled) / melody_module.h / melody_sdk.h / melody_killaura.h /
// melody_fly.h.

#include "melody_module.h"
#include "melody_sdk.h"
#include "melody_killaura.h"
#include "melody_fly.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>

namespace eclient_melody {

static melody::Killaura killaura;
static melody::Fly fly;

// Silent-rotation publication (Melody rotMode == "Silent"): written into the
// PlayerAuthInputPacket at the same offsets the tree's aura uses
// (0x2c pitch / 0x30 yaw / 0x40 head), with a short expiry so a stale
// rotation is never applied after combat stops.
static std::atomic<bool> rotActive{false};
static std::atomic<float> rotPitch{0.f}, rotYaw{0.f};
static std::atomic<long long> rotStamp{0};

static void publishRotation(float pitch, float yaw) {
    rotPitch.store(pitch);
    rotYaw.store(yaw);
    rotStamp.store(std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now().time_since_epoch()).count());
    rotActive.store(true);
}

static void clearRotation() { rotActive.store(false); }

[[maybe_unused]] static void authPacket(void* packet) {
    if (!packet || !rotActive.load()) return;
    const long long now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    if (now - rotStamp.load() > 250) { rotActive.store(false); return; }
    const float pitch = rotPitch.load();
    const float yaw = rotYaw.load();
    std::memcpy(reinterpret_cast<char*>(packet) + 0x2c, &pitch, 4);
    std::memcpy(reinterpret_cast<char*>(packet) + 0x30, &yaw, 4);
    std::memcpy(reinterpret_cast<char*>(packet) + 0x40, &yaw, 4);
}

// Hook site: after the combat-lab tick at the getRuntimeActorList site.
// Feeds the ported Killaura exactly what Melody's onNormalTick expected.
[[maybe_unused]] static void auraTick(LocalPlayer* player, Level* level, GameMode* game,
                                      const std::vector<Mob*>& actors, const vec3_t* playerPos) {
    melody::beginTick(player, level, game, &actors, playerPos);
    if (!killaura.isEnabled()) { melody::endTick(); return; }
    if (panic || inMenu || !player || !level || !game) { melody::endTick(); return; }
#ifdef ECLIENT_COMBAT_LAB
    if (eclient_autouse::busy() || eclient_gatyo::cpvpActive()) { melody::endTick(); return; }
#endif
    // One-sided priority: while the tree's proven aura is enabled, the ported
    // one stands down so the two can never double-attack the same target.
    if (eclient_gatyo_aura::enabled.load()) { melody::endTick(); return; }
    killaura.onNormalTick(player);
    melody::endTick();
}

// Hook site: right after the tree's fly tick in the NormalTick helper, i.e.
// before the original tick consumes velocity, like the tree's own fly modules.
[[maybe_unused]] static void flyTick(LocalPlayer* player) {
    if (!fly.isEnabled()) return;
    if (panic || inMenu || !player) return;
    // Gatyo Fly / Fly2 keep priority; Melody Fly is the experiment.
    if (eclient_bypass_fly::gatoFly || eclient_bypass_fly::bypassFly.load()) return;
    if (eclient_fly2_adapter::enabled.load()) return;
    Level* level = player->getLevel();
    GameMode* game = player->getGameMode();
    melody::beginTick(player, level, game, nullptr, player->getPosition());
    fly.onNormalTick(player);
    melody::endTick();
}

// World exit / menu / panic / death — mirrors eclient_gatyo_aura::reset().
[[maybe_unused]] static void reset() {
    killaura.targetList.clear();
    clearRotation();
}

// --- Menu page ("Melody" button, pageId 9) ----------------------------------

static void drawSettings(melody::Module* module) {
    for (melody::Setting* s : *module->getSettings()) {
        ImGui::PushID(s);
        switch (s->settingType) {
        case melody::SettingType::BOOL: {
            bool value = s->valuePtr->_bool;
            if (ImGui::Checkbox(s->settingName.c_str(), &value)) s->valuePtr->_bool = value;
            break;
        }
        case melody::SettingType::SLIDER: {
            if (s->valueType == melody::ValueType::FLOAT_T) {
                float value = s->valuePtr->_float;
                if (ImGui::SliderFloat(s->settingName.c_str(), &value,
                                       s->minValue->_float, s->maxValue->_float, "%.2f"))
                    s->valuePtr->_float = value;
            } else {
                int value = s->valuePtr->_int;
                if (ImGui::SliderInt(s->settingName.c_str(), &value,
                                     s->minValue->_int, s->maxValue->_int))
                    s->valuePtr->_int = value;
            }
            break;
        }
        case melody::SettingType::ENUM: {
            int value = *s->enumValue;
            if (ImGui::Combo(s->settingName.c_str(), &value,
                             [](void* data, int idx) { return ((const std::vector<std::string>*)data)->at(idx).c_str(); },
                             (void*)&s->enumList, (int)s->enumList.size()))
                *s->enumValue = value;
            break;
        }
        case melody::SettingType::COLOR: {
            float value[4] = {s->colorPtr[0], s->colorPtr[1], s->colorPtr[2], s->colorPtr[3]};
            if (ImGui::ColorEdit4(s->settingName.c_str(), value))
                for (int i = 0; i < 4; i++) s->colorPtr[i] = value[i];
            break;
        }
        }
        ImGui::PopID();
    }
}

static void drawModuleRow(melody::Module* module) {
    bool on = module->isEnabled();
    if (ImGui::Checkbox(module->getName().c_str(), &on)) module->setEnabled(on);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", module->getDescription().c_str());
    drawSettings(module);
    ImGui::Separator();
}

// Per-module entry points, dispatched from module_menu.h's settings panel
// (the Combat/Movement module lists). Non-static on purpose: module_menu.h
// forward-declares them and is included earlier in the single translation
// unit. Each one carries its own enable checkbox, like eclient_gatyo_aura::ui().
void killauraUI() {
    drawModuleRow(&killaura);
    ImGui::Text("Targets: %d", (int)killaura.targetList.size());
}

void flyUI() {
    drawModuleRow(&fly);
    // The fallback, one click away.
    bool gatyoOn = eclient_bypass_fly::gatoFly;
    if (ImGui::Checkbox("Gatyo Fly (fallback)", &gatyoOn)) eclient_bypass_fly::gatoFly = gatyoOn;
    ImGui::TextWrapped("Melody Fly stands down while Gatyo Fly or Fly2 is enabled. Velocity writes can trigger server corrections.");
}

[[maybe_unused]] static void ui() {
    ImGui::TextWrapped("Melody PC port (special edition test). Module logic from the Melody 1.20.51 Windows client; hooks, offsets and input come from this tree. Unverified on device.");
    ImGui::Separator();
    killauraUI();
    ImGui::Separator();
    flyUI();
}

} // namespace eclient_melody
