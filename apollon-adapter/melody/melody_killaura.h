#pragma once
// Melody Killaura, ported for the E-Client special edition.
//
// Source: Melody PC client (Client/ModuleManager/Modules/Combat/Killaura.cpp/.h).
// Kept from Melody: the scan -> filter -> sort -> attack pipeline, Single/Multi
// modes, the hurt-time check, the attack-delay counter, Melody's GetRotations
// math and the silent-rotation concept (rotMode), plus the setting layout.
// Adapted (mobile, this tree's proven facilities):
//   - Target source: Melody iterated Level::getRuntimeActorList() directly.
//     Players come from GameplayUserManager::forEachActivePlayer and mobs from
//     the shared actor list, mirroring what eclient_gatyo_aura verifies.
//   - Validity: health, isAttackableGamemode, antibot heuristics, friend list
//     and MobDetected — the checks this tree already ships, not Melody's PC
//     TargetUtils (its team/visibility logic was Windows-version specific).
//   - Attack: player->swing() + game->attack(target, true), the tree's proven
//     combat idiom. Melody's InteractPacket LEFT_CLICK pre-send is NOT ported
//     (no verified packet-construction facility in this tree).
//   - Silent rotations: Melody rewrote PlayerAuthInputPacket on send; here the
//     rotation is published and written at the packet hook by
//     eclient_melody::authPacket, using the same packet offsets the tree's
//     aura uses (0x2c pitch / 0x30 yaw / 0x40 head).
// NOT ported (no verified mobile facility yet):
//   - automatic best-weapon selection (Melody's getBestWeaponSlot walks
//     Inventory::getItemStack; the PlayerInventory -> Inventory offset is not
//     established yet, so Switch=Full uses a manual hotbar slot setting)
//   - Melody's Silent switch mode (local switch + MobEquipmentPacket +
//     restore — needs the ClientInstance -> loopbackPacketSender offset)
//   - wall/visibility range (BlockSource::getSeenPercent not available)
//   - the 2D range-circle / target visuals (worldToScreen camera math differs)
//
// INCLUDED FROM main.cpp ONLY, after hook_classes.h / variables.h.

#include "melody_module.h"
#include "melody_sdk.h"

// Rotation publication is defined in melody_integration.h, later in the same
// translation unit; forward-declared here for the ported module.
namespace eclient_melody {
static void publishRotation(float pitch, float yaw);
static void clearRotation();
}

namespace melody {

static const float kMelPi = 3.14159265358979323846f;

class Killaura : public Module {
public:
    float targetRange = 7.f;
    float wallRange = 5.f;      // kept for parity; unused (visibility not ported)
    int Mode = 0;               // 0 Single, 1 Multi (Melody's Mode)
    int rotMode = 1;            // 0 None, 1 Silent packet (subset of Melody's modes)
    vec2_t rotAngle;
    int switchMode = 0;         // 0 None, 1 Full (Melody's Silent waits for the packet sender offset)
    int weaponSlot = 0;         // hotbar slot for Switch=Full until auto best-weapon lands
    bool attackMob = false;
    bool hurttime = false;
    int attackDelay = 2;
    int attackDelayTick = 0;

    std::vector<Actor*> targetList;

    Killaura() : Module("Melody KillAura", "Melody PC port: auto attack players/mobs around you.", Category::COMBAT) {
        addSlider<float>("Target Range", "Players/Mobs have range lower than this will be targeted", ValueType::FLOAT_T, &targetRange, 3.f, 12.f);
        addEnumSetting("Mode", "NULL", { "Single", "Multi" }, &Mode);
        addEnumSetting("Rotation", "NULL", { "None", "Silent" }, &rotMode);
        addEnumSetting("Switch", "NULL", { "None", "Full" }, &switchMode);
        addSlider<int>("Weapon slot", "Hotbar slot used when Switch is Full (auto best-weapon needs the inventory offset)", ValueType::INT_T, &weaponSlot, 0, 8);
        addBoolCheck("Attack Mob", "If u want attack mob or not", &attackMob);
        addBoolCheck("Hurttime check", "NULL", &hurttime);
        addSlider<int>("Attack delay", "NULL", ValueType::INT_T, &attackDelay, 0, 20);
    }

    void onDisable() override {
        targetList.clear();
        eclient_melody::clearRotation();
    }

private:
    // Melody's GetRotations, verbatim math on the tree's vector types.
    static vec2_t GetRotations(vec3_t playerEyePos, vec3_t targetPos) {
        float dx = targetPos.x - playerEyePos.x;
        float dy = targetPos.y - playerEyePos.y;
        float dz = targetPos.z - playerEyePos.z;
        float yaw = std::atan2(dz, dx) * 180.0f / kMelPi;
        float pitch = std::atan2(dy, std::sqrt(dx * dx + dz * dz)) * 180.0f / kMelPi;
        return { -pitch, yaw - 90 };
    }

    static float dist2(const vec3_t& from, Actor* actor) {
        const vec3_t* p = actor->getPosition();
        if (!p) return 1e30f;  // no position -> never in range
        float x = p->x - from.x, y = p->y - from.y, z = p->z - from.z;
        return x * x + y * y + z * z;
    }

    // Adapted TargetUtils::isTargetValid, using this tree's proven checks.
    static bool playerValid(LocalPlayer* self, Player& other) {
        if (&other == self) return false;
        const std::string& name = other.getName();
        if (std::find(friendList.begin(), friendList.end(), name) != friendList.end()) return false;
        if (other.getHealth() <= 0 || !other.isAttackableGamemode()) return false;
        if (antiBot) {
            const vec2_t* box = other.getAABBDim();
            if (!box || name.size() < 2 || other.getNameTag().size() < 2) return false;
            if (box->y < .05f || box->x < .05f || box->y > 2.1f || box->x > 10.9f) return false;
        }
        return true;
    }

    static bool mobValid(LocalPlayer* self, Mob* mob) {
        if (!mob || mob == self) return false;
        const int type = mob->getEntityTypeId();
        // Crystals are never aura targets in this tree (MobDetected's default
        // accepts type 71; the explicit 71/319 rejects keep that guarantee).
        if (type == 71 || type == 319 || !MobDetected(type)) return false;
        if (mob->getHealth() <= 0) return false;
        if (std::find(botList.begin(), botList.end(), mob->getNameTag()) != botList.end()) return false;
        return true;
    }

    void collectTargets(LocalPlayer* localPlayer) {
        targetList.clear();
        Level* level = melody::getLevel();
        if (!level) return;

        const vec3_t origin = melody::playerPos();
        const float range2 = targetRange * targetRange;

        // Players: the verified path on this build (see eclient_gatyo_aura).
        auto* manager = level->getGameplayUserManager();
        if (manager) {
            manager->forEachActivePlayer([&](Player& other) {
                if (playerValid(localPlayer, other) && dist2(origin, &other) <= range2)
                    targetList.push_back(&other);
                return true;
            }, true);
        }

        // Mobs: Melody's attackMob option over the shared verified actor list.
        if (attackMob) {
            for (Mob* mob : melody::getActorList()) {
                if (!mobValid(localPlayer, mob)) continue;
                if (dist2(origin, mob) <= range2) targetList.push_back(mob);
            }
        }

        std::sort(targetList.begin(), targetList.end(),
                  [&](Actor* a, Actor* b) { return dist2(origin, a) < dist2(origin, b); });
    }

    void attack(LocalPlayer* localPlayer, GameMode* game, Actor* target) {
        // Melody sent InteractPacket(LEFT_CLICK) before attacking; that packet
        // facility is not ported, so the tree's proven idiom is used as-is.
        if (hurttime && static_cast<Mob*>(target)->getHurtTime() > 0) return;
        localPlayer->swing();
        game->attack(target, true);
    }

public:
    void onNormalTick(void* actor) override {
        auto* localPlayer = static_cast<LocalPlayer*>(actor);
        GameMode* game = melody::getGameMode();
        if (!localPlayer || !game) return;

        collectTargets(localPlayer);

        if (targetList.empty()) return;

        if (attackDelayTick >= attackDelay) {
            // Melody's switchMode "Full": switch to the weapon slot and keep
            // it, like a real player tap. The automatic best-weapon search
            // (Melody's getBestWeaponSlot over Inventory::getItemStack)
            // additionally needs the PlayerInventory -> Inventory offset,
            // so the slot is a manual setting until then. switchMode "Silent"
            // (local switch + MobEquipmentPacket + restore) waits for the
            // loopback packet sender offset.
            auto* plrInv = melody::getPlayerInventory(localPlayer);
            if (switchMode == 1 && plrInv) {
                const int slot = weaponSlot;
                const int current = plrInv->getSelectedSlot();
                if (slot >= 0 && slot < 9 && slot != current) plrInv->setSelectedSlot(slot);
            }
            if (Mode == 1) {
                for (Actor* target : targetList) attack(localPlayer, game, target);
            } else {
                attack(localPlayer, game, targetList[0]);
            }

            // Melody computed the rotation against the first target, 0.9 below
            // its position, every attack tick (harmless in Single mode too).
            const vec3_t* targetPos = targetList[0]->getPosition();
            if (targetPos) {
                vec3_t aim = *targetPos;
                aim.y -= 0.9f;
                rotAngle = GetRotations(melody::playerPos(), aim);
                if (rotMode == 1) eclient_melody::publishRotation(rotAngle.x, rotAngle.y);
            }

            attackDelayTick = 0;
        } else {
            attackDelayTick++;
        }
    }
};

} // namespace melody
