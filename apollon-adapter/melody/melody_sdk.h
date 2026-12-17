#pragma once
// Melody SDK/GameData shim for the E-Client special edition.
//
// On PC, Melody resolved the game through libhat signatures against the
// Windows binary (SDK/GameData.h `mc` + 71 SDK classes). Windows signatures
// are meaningless on the Android ARM64 build, so this shim re-implements the
// small access surface Melody's modules actually use, using only facilities
// that are proven in this tree:
//   - hook_classes.h accessors (Actor::getPosition/getRotation/getHealth/...,
//     Player::getGameMode, Level::getGameplayUserManager/getRuntimeActorList,
//     GameMode::attack, LocalPlayer::swing)
//   - eclient_bypass_fly's shared joystick/auth-input readers (FlyReadInput,
//     FlyVelocity) that the tree's own fly modules already use
//
// INCLUDED FROM main.cpp ONLY, after hook_classes.h / variables.h /
// gatyo_bypass_fly.h / fly2_adapter.h — the Apollon tree headers have no
// include guards and must not be re-included here.

#include <vector>
#include <cstdint>

namespace melody {

// What Melody's modules read from WASD/space/shift, expressed the mobile way:
// the joystick direction (world space) and the fly up/down intents, both
// already recorded by gatyo_bypass_fly from the game's own input pipeline.
struct MoveInput {
    bool moving = false;
    float dirX = 0.f, dirZ = 0.f;
    bool up = false, down = false;
};

// Per-tick context, populated by eclient_melody dispatch before module ticks.
// Mirrors what Melody's GameData singleton handed out, minus the singletons.
static struct Context {
    LocalPlayer* player = nullptr;
    Level* level = nullptr;
    GameMode* gameMode = nullptr;
    const std::vector<Mob*>* actors = nullptr;
    const vec3_t* playerPos = nullptr;
} ctx;

[[maybe_unused]] static void beginTick(LocalPlayer* player, Level* level, GameMode* gameMode,
                                       const std::vector<Mob*>* actors, const vec3_t* playerPos) {
    ctx.player = player;
    ctx.level = level;
    ctx.gameMode = gameMode;
    ctx.actors = actors;
    ctx.playerPos = playerPos;
}

[[maybe_unused]] static void endTick() {
    ctx.player = nullptr;
    ctx.level = nullptr;
    ctx.gameMode = nullptr;
    ctx.actors = nullptr;
    ctx.playerPos = nullptr;
}

// --- Melody `mc` (GameData) facade -------------------------------------------------

[[maybe_unused]] static LocalPlayer* getLocalPlayer() { return ctx.player; }

[[maybe_unused]] static GameMode* getGameMode() {
    if (ctx.gameMode) return ctx.gameMode;
    return ctx.player ? ctx.player->getGameMode() : nullptr;
}

[[maybe_unused]] static Level* getLevel() {
    if (ctx.level) return ctx.level;
    return ctx.player ? ctx.player->getLevel() : nullptr;
}

// Melody's `region` (BlockSource) — resolved lazily like the PC client did.
[[maybe_unused]] static BlockSource* getRegion() {
    return ctx.player ? ctx.player->getDimensionBlockSource() : nullptr;
}

// Melody iterated Level::getRuntimeActorList() directly; on this tree the
// verified list is produced once per tick at the aura call site and shared.
[[maybe_unused]] static const std::vector<Mob*>& getActorList() {
    static const std::vector<Mob*> emptyList;
    return ctx.actors ? *ctx.actors : emptyList;
}

[[maybe_unused]] static const vec3_t& playerPos() {
    static const vec3_t zero;
    return ctx.playerPos ? *ctx.playerPos : zero;
}

// --- Inventory (user-corroborated offsets, 1.21.111 ARM64) ---------------------------
// Player -> PlayerInventory*: +0x570, PlayerInventory -> selectedSlot: +0x10.
// Provenance: user device/source analysis rated "strongly supported";
// selectedSlot +0x10 matches Melody's PC SDK (PlayerInventory.h BUILD_ACCESS)
// verbatim. Pointer/field values only — no method ABI involved.
class MelodyPlayerInventory {
public:
    int getSelectedSlot() const {
        return *reinterpret_cast<const int*>(reinterpret_cast<uintptr_t>(this) + 0x10);
    }
    void setSelectedSlot(int slot) {
        *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(this) + 0x10) = slot;
    }
};

[[maybe_unused]] static MelodyPlayerInventory* getPlayerInventory(LocalPlayer* player) {
    if (!player) return nullptr;
    return *reinterpret_cast<MelodyPlayerInventory**>(reinterpret_cast<uintptr_t>(player) + 0x570);
}

// --- Input and motion ---------------------------------------------------------------

// Melody: mc.isKeyDown('W'/'A'/'S'/'D'), VK_SPACE, VK_SHIFT.
// Mobile: joystick direction + fly up/down from the shared bypass-fly readers.
[[maybe_unused]] static MoveInput getMoveInput() {
    MoveInput out;
    if (!ctx.player) return out;
    const eclient_bypass_fly::FlyInput in = eclient_bypass_fly::FlyReadInput(ctx.player);
    out.moving = in.moving;
    out.dirX = in.dirX;
    out.dirZ = in.dirZ;
    out.up = in.up;
    out.down = in.down;
    return out;
}

// Melody: localPlayer->stateVectorComponent->velocity (Windows layout).
// Mobile: the same StateVector the tree's fly modules write, via FlyVelocity.
[[maybe_unused]] static vec3_t* getVelocity(LocalPlayer* player) {
    return eclient_bypass_fly::FlyVelocity(player);
}

[[maybe_unused]] static vec3_t* getPosition(LocalPlayer* player) {
    return player ? player->getPosition() : nullptr;
}

} // namespace melody
