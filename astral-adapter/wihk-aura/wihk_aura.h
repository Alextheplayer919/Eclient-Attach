#pragma once
// WIHK KillAura: standalone killaura ported from the NIBIRU client's
// KillauraWIHK module ("Hexagonal matrix synchronization protocol"). It is a
// SEPARATE module from the Gatyo KillAura: own toggle, own settings, own
// rotations, own target list. It intentionally never runs together with the
// Gatyo aura — both write the outgoing auth-input rotation, so while the
// Gatyo aura is enabled this module stands down entirely.
//
// Port notes and honest deviations from the NIBIRU source:
// - EatStop is ported through the Combat Lab's eating window instead of the
//   source's getItemUseDuration (which has no verified offset here): the tick
//   goes inert while AcEatingActive() holds — i.e. holding a golden/enchanted
//   golden apple within ~1.5 s of using one. The window is armed by the
//   useItemOn FastBridge hook (a1 is the ItemStack of the touch), the same
//   mechanism the AutoCrystal suite's EatStop uses. Without ASTRAL_COMBAT_LAB
//   the window does not exist and the toggle is not shown at all.
// - "Prediction" was a dead setting in the source (registered, never read); it
//   is not ported. The velocity history lives behind WIHK Rots, as in the source.
// - WallRange used BlockSource::getSeenPercent, which this base has no offset
//   for; the wall check here is a coarse straight line sampled every half
//   block that rejects the line only when a solid block sits on it.
// - Mobs extends the target set (non-player actors, crystals excluded) on top
//   of players, like the source's TargetUtil flag; friends from the friend
//   list are never targeted, and Anti Bot filtering applies when enabled.
// - Target visibility for >wallRange targets is geometry-only; there is no
//   server-side occlusion oracle here, same limitation as GaxSkyOpen.
#include "setting_desc.h"
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef ASTRAL_COMBAT_LAB
// Declared with the internal linkage the definition carries (combat-lab/crystal_common.h, included later).
namespace astral_gatyo_aura { static bool AcEatingActive(LocalPlayer* lp); }
#endif

namespace astral_wihk_aura {

using GaxV3 = astral_gatyo_aura::GaxV3;
using GaxRot = astral_gatyo_aura::GaxRot;
using GaxBox = astral_gatyo_aura::GaxBox;

static const float kWihkRad2Deg = 57.295776f;
static const float kWihkDeg2Rad = 0.0174533f;

enum WihkRotation { WIHK_ROT_NONE, WIHK_ROT_NORMAL, WIHK_ROT_STRAFE, WIHK_ROT_EDGE, WIHK_ROT_SMOOTH, WIHK_ROT_SNAP, WIHK_ROT_PITCH, WIHK_ROT_BRYANPITCH, WIHK_ROT_COUNT };
static const char* const kWihkRotNames[WIHK_ROT_COUNT] = {"None", "Normal", "Strafe", "Edge", "Smooth", "Snap", "pitch", "Bryanpitch"};
enum WihkMetaRot { WIHK_META_NORMAL, WIHK_META_SMALL, WIHK_META_LONG, WIHK_META_COUNT };
static const char* const kWihkMetaRotNames[WIHK_META_COUNT] = {"Normal", "Small", "Long"};
enum WihkAimPos { WIHK_AIM_BODY, WIHK_AIM_EYES, WIHK_AIM_COUNT };
static const char* const kWihkAimNames[WIHK_AIM_COUNT] = {"Body", "Eyes"};
static const char* const kWihkHitTypeNames[2] = {"Single", "Multi"};
static const char* const kWihkWeaponNames[3] = {"None", "Switch", "Spoof"};
static const char* const kWihkModeNames[4] = {"Off", "Anti Counter", "Smart", "Hybrid"};
// Legacy mode indices kept aligned with the source enum positions in the UI:
// mode 1 Normal, 2 Strafe, 3 Edge, 4 Smooth, 5 Snap, 6 pitch, 7 Bryanpitch.

static std::atomic<bool> enabled{false};
static std::atomic<float> range{5.0f}, wallRange{3.0f};
static std::atomic<bool> mobs{false};
static std::atomic<bool> eatStop{false};
static std::atomic<bool> spawnDelay{true};
static std::atomic<int> spawnDelayMs{500};
static std::atomic<int> aps{15};
static std::atomic<int> hitType{0};
static std::atomic<int> packets{1};
static std::atomic<int> hitChance{100};
static std::atomic<int> hitAttempts{1};
static std::atomic<int> weapon{0};
static std::atomic<int> rotations{WIHK_ROT_NORMAL};
static std::atomic<int> metaRots{WIHK_META_NORMAL};
static std::atomic<int> aimPos{WIHK_AIM_BODY};
static std::atomic<int> yOffset{0};
static std::atomic<bool> bodyYawOn{true};
static std::atomic<bool> randomize{false};
static std::atomic<float> minX{0.0f}, maxX{0.0f}, minY{0.0f}, maxY{0.0f};
static std::atomic<bool> orbit{false};
static std::atomic<float> orbitRange{3.0f};
static std::atomic<int> wihkRots{0};
static std::atomic<float> intensity{2.0f};
static std::atomic<int> delay{10};
static std::atomic<float> smoot{100.0f};
static std::atomic<int> smoothMode{0};   // Linear, Bezier, Exponential, Sine
static std::atomic<float> smoothSpeed{5.0f};
static std::atomic<float> bezierTension{0.5f};
static std::atomic<float> snapThreshold{15.0f};
static std::atomic<float> snapSpeed{100.0f};
static std::atomic<bool> ring{true};
static float ringColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};

static std::vector<Actor*> targets;
static std::deque<GaxV3> history;
static std::unordered_map<Actor*, std::chrono::steady_clock::time_point> firstSeen;
static std::chrono::steady_clock::time_point lastTick{};
static float apsCarry = 0.0f;
static float orbitAngle = 0.0f;
static float bodyEase = 0.0f;
static bool rotating = false;
static GaxRot aimRot{}, lastRot{}, outRot{};
static float bezT = 0.0f;
static GaxRot bezCtrl{}, bezStart{}, bezEnd{};
static float sharedBodyYaw = 0.0f;
static bool running = false;

// ------------------------------------------------------------- helpers
static float wrap180(float a) {
    if (!std::isfinite(a)) return 0.0f;
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

static GaxRot lookAt(const GaxV3& from, const GaxV3& to) {
    const GaxV3 d{to.x - from.x, to.y - from.y, to.z - from.z};
    const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (len < 0.0001f) return GaxRot{0.0f, 0.0f};
    return GaxRot{std::asin(d.y / len) * -kWihkRad2Deg, -std::atan2(d.x, d.z) * kWihkRad2Deg};
}

static GaxRot wrapClamp(GaxRot r) {
    r.y = wrap180(r.y);
    if (r.x > 89.0f) r.x = 89.0f;
    else if (r.x < -89.0f) r.x = -89.0f;
    return r;
}

static float rand01() { return (float)std::rand() / 32767.0f; }
static float randf(float lo, float hi) { return rand01() * (hi - lo) + lo; }
static float dist(const GaxV3& a, const GaxV3& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// Published rotation consumed by the applyLocal/applyPacket hooks. The packet
// always gets the full outRot; the local camera honors the per-mode rules the
// same way the NIBIRU hook wrote them to the player rotation directly.
struct Published {
    bool active = false;
    float pitch = 0.0f, yaw = 0.0f, head = 0.0f, body = 0.0f;
    bool applyYaw = true;
    std::chrono::steady_clock::time_point time{};
};
static std::mutex publishMutex;
static Published published;
static void publish(bool active, float pitch, float yaw, float head, float body, bool applyYaw) {
    std::lock_guard<std::mutex> guard(publishMutex);
    published = {active, pitch, yaw, head, body, applyYaw, std::chrono::steady_clock::now()};
}
static void publishOff() { publish(false, 0.0f, 0.0f, 0.0f, sharedBodyYaw, true); }
static Published current() {
    std::lock_guard<std::mutex> guard(publishMutex);
    auto result = published;
    if (!enabled.load() || std::chrono::steady_clock::now() - result.time > std::chrono::milliseconds(500)) result.active = false;
    return result;
}

// ------------------------------------------------------- ring rendering
static std::mutex ringMutex;
static GaxBox ringBox{};
static bool ringActive = false;
static void publishRing(const GaxBox& box, bool on) {
    std::lock_guard<std::mutex> guard(ringMutex);
    ringBox = box;
    ringActive = on;
}

// ----------------------------------------------------------------- reset
static void reset() {
    targets.clear();
    history.clear();
    firstSeen.clear();
    apsCarry = 0.0f;
    orbitAngle = 0.0f;
    bodyEase = 0.0f;
    rotating = false;
    lastRot = outRot = GaxRot{0.0f, 0.0f};
    bezT = 0.0f;
    bezCtrl = bezStart = bezEnd = GaxRot{0.0f, 0.0f};
    sharedBodyYaw = 0.0f;
    publishRing(GaxBox{}, false);
    publishOff();
    running = false;
}

// Best hotbar slot by base damage, same table as the Gatyo aura.
static int wihkBestWeaponSlot(LocalPlayer* player) {
    return astral_gatyo_aura::GaxBestWeaponSlot(player);
}
static void wihkSwitchSend(LocalPlayer* player, void* ci, int slot) {
    void* container = astral_gatyo_aura::GaxSwitchInventory(player);
    if (!container) return;
    astral_gatyo_aura::GaxSwitchSend(player, ci, container, slot);
}
static int wihkClientSlot(LocalPlayer* player) {
    void* pi = *reinterpret_cast<void**>(reinterpret_cast<char*>(player) + 1392);
    return pi ? *reinterpret_cast<int*>(reinterpret_cast<char*>(pi) + 16) : -1;
}
static void wihkSetClientSlot(LocalPlayer* player, int slot) {
    void* pi = *reinterpret_cast<void**>(reinterpret_cast<char*>(player) + 1392);
    if (!pi) return;
    *reinterpret_cast<int*>(reinterpret_cast<char*>(pi) + 16) = slot;
}

// Straight line between eyes and target: reject only when a solid block sits
// on it. Sampled every half a block; fine for the few targets in the
// wallRange..range band. Distances within wallRange never need the check.
static bool wihkLineOpen(BlockSource* region, const GaxV3& from, const GaxV3& to) {
    if (!region) return true;
    GaxV3 d{to.x - from.x, to.y - from.y, to.z - from.z};
    const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (len < 0.25f) return true;
    const int steps = (int)(len / 0.5f) + 1;
    for (int i = 1; i < steps; ++i) {
        const float t = (float)i / (float)steps;
        vec3_ti pos{(int)std::floorf(from.x + d.x * t), (int)std::floorf(from.y + d.y * t), (int)std::floorf(from.z + d.z * t)};
        Block* b = region->getBlock(pos);
        if (b && !b->isAir()) return false;
    }
    return true;
}

// --------------------------------------------------------- curve (Smooth)
static GaxRot curve(const GaxRot& from, const GaxRot& to, float dt) {
    const float dp = to.x - from.x;
    const float dyRaw = to.y - from.y;
    const float dy = wrap180(dyRaw);
    const float v = dt * smoothSpeed.load();
    switch (smoothMode.load()) {
        case 0: {  // Linear
            const float k = std::min(v, 1.0f);
            return GaxRot{from.x + dp * k, from.y + dy * k};
        }
        case 1: {  // Bezier
            bezT += v * 0.1f;
            if (bezT >= 1.0f) {
                bezT = 0.0f;
                bezStart = from;
                bezEnd = to;
                bezCtrl = GaxRot{bezierTension.load() * dyRaw * 0.1f + (from.x + to.x) * 0.5f,
                                 bezierTension.load() * dp * 0.1f + (from.y + to.y) * 0.5f};
            }
            const float t = bezT, u = 1.0f - t;
            return GaxRot{u * u * bezStart.x + 2.0f * u * t * bezCtrl.x + t * t * bezEnd.x,
                          u * u * bezStart.y + 2.0f * u * t * bezCtrl.y + t * t * bezEnd.y};
        }
        case 2: {  // Exponential
            const float t = std::min(v, 1.0f);
            float e = 0.0f;
            if (t == 1.0f) e = 1.0f;
            else if (t != 0.0f) e = (t < 0.5f ? std::pow(2.0f, 20.0f * t - 10.0f) : 2.0f - std::pow(2.0f, 10.0f - 20.0f * t)) * 0.5f;
            return GaxRot{from.x + dp * e, from.y + dy * e};
        }
        case 3: {  // Sine
            const float e = -(std::cos(std::min(v, 1.0f) * 3.14159265f) - 1.0f) * 0.5f;
            return GaxRot{from.x + dp * e, from.y + dy * e};
        }
    }
    return to;
}

static void attack(LocalPlayer* lp, Actor* target, GameMode* game) {
    const GaxV3 self = astral_gatyo_aura::GaxPos(lp);
    const GaxV3 t = astral_gatyo_aura::GaxPos(target);
    const float distance = dist(self, t);
    int n = packets.load();
    if (distance < 3.5f) n *= 2;
    else if (distance > 10.0f) n = std::max(n / 2, 1);

    if (std::rand() % 100 < hitChance.load()) {
        for (int a = 0; a < hitAttempts.load(); ++a)
            for (int i = 0; i < n; ++i) game->attack(target, true);
    }
    lp->swing();
}

// -------------------------------------------------------------- tick
static void tick(LocalPlayer* player, Level* level, GameMode* game, const std::vector<Mob*>& actors, void* ci = nullptr, BlockSource* region = nullptr) {
    rotating = false;
    if (!enabled.load() || panic || inMenu || !player || !level || !game || !astral_gatyo_aura::GaxValid(player)) {
        if (running) reset();
        return;
    }
    // Standalone from the Gatyo aura: whoever enabled the Gatyo aura owns the
    // outgoing rotations, this module stays fully inert until it is off.
    if (astral_gatyo_aura::enabled.load()) {
        if (running) reset();
        publishRing(GaxBox{}, false);
        return;
    }
#ifdef ASTRAL_COMBAT_LAB
    if (eatStop.load() && astral_gatyo_aura::AcEatingActive(player)) { publishOff(); publishRing(GaxBox{}, false); return; }
#endif
    if (!running) {
        running = true;
        lastTick = std::chrono::steady_clock::now();
        apsCarry = 0.0f;
        lastRot = outRot = GaxRot{0.0f, 0.0f};
        if (vec2_t* r = player->getRotation()) { lastRot = outRot = GaxRot{r->x, r->y}; sharedBodyYaw = r->y; bodyEase = r->y; }
    }

    auto origin = astral_gatyo_aura::GaxPos(player);
    const float radiusSq = range.load() * range.load();
    const float wallSq = wallRange.load() * wallRange.load();
    const auto now = std::chrono::steady_clock::now();
    apsCarry += std::chrono::duration<float>(now - lastTick).count();
    lastTick = now;
    const int swings = (int)(aps.load() * apsCarry);
    if (swings > 0) apsCarry -= (float)swings / (float)aps.load();

    targets.clear();
    std::unordered_map<Actor*, std::chrono::steady_clock::time_point> seen;
    auto add = [&](Actor* a) {
        if (!a || a == player || !astral_gatyo_aura::GaxValid(a)) return;
        const GaxBox& b = astral_gatyo_aura::GaxAABB(a);
        float d = astral_gatyo_aura::GaxClosestDistSq(origin, b);
        if (!std::isfinite(d) || d > radiusSq) return;
        if (d > wallSq) {
            GaxV3 mid{(b.lower.x + b.upper.x) * 0.5f, (b.lower.y + b.upper.y) * 0.5f, (b.lower.z + b.upper.z) * 0.5f};
            GaxV3 eyes = origin;
            if (!wihkLineOpen(region, eyes, mid)) return;  // wall: outside wall range, LOS blocked
        }
        if (spawnDelay.load()) {
            auto it = firstSeen.find(a);
            seen[a] = it != firstSeen.end() ? it->second : now;
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - seen[a]).count() < spawnDelayMs.load()) return;
        }
        targets.push_back(a);
    };

    auto* manager = level->getGameplayUserManager();
    if (manager) manager->forEachActivePlayer([&](Player& other) {
        if (&other == player) return true;
        if (!astral_gatyo_aura::GaxValid(&other)) return true;
        const auto& name = other.getName();
        if (std::find(friendList.begin(), friendList.end(), name) != friendList.end() ||
            std::find(botList.begin(), botList.end(), name) != botList.end()) return true;
        if (other.getHealth() <= 0 || !other.isAttackableGamemode()) return true;
        if (antiBot) { auto* box = other.getAABBDim(); if (!box || name.size() < 2 || other.getNameTag().size() < 2 || box->y < 0.05f || box->x < 0.05f || box->y > 2.1f || box->x > 10.9f) return true; }
        add(&other);
        return true;
    }, true);

    if (mobs.load()) {
        for (Mob* mob : actors) {
            if (!mob || mob == player) continue;
            int type = mob->getEntityTypeId();
            // 71 = armor stand; 319 = player: never crystals, never players twice.
            if (type == 71 || type == 319 || !MobDetected(type)) continue;
            if (mob->getHealth() <= 0) continue;
            add(mob);
        }
    }
    firstSeen.swap(seen);

    if (targets.empty()) {
        history.clear();
        publishOff();
        publishRing(GaxBox{}, false);
        return;
    }

    std::sort(targets.begin(), targets.end(), [&](Actor* a, Actor* b) {
        return astral_gatyo_aura::GaxClosestDistSq(origin, astral_gatyo_aura::GaxAABB(a)) <
               astral_gatyo_aura::GaxClosestDistSq(origin, astral_gatyo_aura::GaxAABB(b));
    });
    Actor* main = targets.front();
    const GaxV3 mainPos = astral_gatyo_aura::GaxPos(main);

    history.push_front(mainPos);
    while (history.size() > (size_t)delay.load() + 5) history.pop_back();
    rotating = true;
    publishRing(astral_gatyo_aura::GaxAABB(main), ring.load());

    if (rotations.load() == WIHK_ROT_STRAFE || rotations.load() == WIHK_ROT_EDGE) {
        orbitAngle += 5.0f;
        if (orbitAngle >= 360.0f) orbitAngle = 0.0f;
    }

    // ---------------------------------------------------- attack section
    if (swings > 0) {
        int oldSlot = wihkClientSlot(player);
        bool switched = false;
        if (weapon.load() != 0) {
            int best = wihkBestWeaponSlot(player);
            if (best >= 0 && best < 9 && best != oldSlot) {
                wihkSetClientSlot(player, best);
                if (weapon.load() == 2) wihkSwitchSend(player, ci, best);
                switched = true;
            }
        }
        for (Actor* t : targets) {
            for (int i = 0; i < swings; ++i) attack(player, t, game);
            if (hitType.load() == 0) break;  // Single
        }
        if (weapon.load() == 2 && switched && oldSlot >= 0 && oldSlot < 9) {
            wihkSetClientSlot(player, oldSlot);
            wihkSwitchSend(player, ci, oldSlot);
        }
    }

    // ------------------------------------------------- rotation section
    const GaxBox& bb = astral_gatyo_aura::GaxAABB(main);
    const GaxV3 tPos = mainPos;
    const float distance = dist(tPos, origin);
    aimRot = lookAt(origin, GaxV3{tPos.x, aimPos.load() == WIHK_AIM_EYES ? tPos.y : (bb.lower.y + bb.upper.y) * 0.5f, tPos.z});
    if (randomize.load()) { aimRot.y += randf(minX.load(), maxX.load()); aimRot.x += randf(minY.load(), maxY.load()); }
    aimRot.x -= (float)yOffset.load();

    if (wihkRots.load() > 0 && history.size() >= 5) {
        const bool jitter = (wihkRots.load() == 2) || (wihkRots.load() == 3 && distance < 3.0f);
        if (jitter) {
            aimRot.x += randf(-intensity.load(), intensity.load());
            aimRot.y += randf(-intensity.load() * 0.5f, intensity.load() * 0.5f);
        } else {
            GaxV3 vel{0.0f, 0.0f, 0.0f};
            for (size_t i = 0; i + 1 < history.size(); ++i) {
                vel.x += history[i].x - history[i + 1].x;
                vel.y += history[i].y - history[i + 1].y;
                vel.z += history[i].z - history[i + 1].z;
            }
            const float n = (float)std::max<size_t>(history.size() - 1, 1);
            vel.x /= n; vel.y /= n; vel.z /= n;
            const float speed = std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
            if (speed > 0.1f) {
                const GaxV3 d{tPos.x - origin.x, tPos.y - origin.y, tPos.z - origin.z};
                aimRot = wrapClamp(lookAt(origin, GaxV3{tPos.x - d.z * 0.3f, tPos.y, tPos.z + d.x * 0.3f}));
            }
        }
    }

    if (metaRots.load() == WIHK_META_SMALL) aimRot = lookAt(origin, tPos);
    else if (metaRots.load() == WIHK_META_LONG) aimRot = lookAt(origin, GaxV3{tPos.x, tPos.y + 0.1f, tPos.z});

    const int mode = rotations.load();

    // Orbit override: aim around the back of the target while in range.
    if (orbit.load()) {
        const float thr = 10.5f - orbitRange.load();
        if (thr >= distance) {
            const float a = (astral_gatyo_aura::GaxYaw(main) + 180.0f) * kWihkDeg2Rad;
            const float r = thr * 0.5f;
            aimRot = wrapClamp(lookAt(origin, GaxV3{tPos.x - std::cos(a) * r, tPos.y, tPos.z - std::sin(a) * r}));
            outRot = aimRot;
            lastRot = outRot;
            sharedBodyYaw = bodyYawOn.load() ? outRot.y : sharedBodyYaw;
            publish(true, outRot.x, outRot.y, outRot.y, sharedBodyYaw, true);
            return;
        }
    }

    // smoothing model on top of aimRot
    outRot = wrapClamp(aimRot);
    if (smoot.load() < 100.0f) {
        const float k = smoot.load() / 100.0f;
        outRot = GaxRot{lastRot.x + (outRot.x - lastRot.x) * k, lastRot.y + (outRot.y - lastRot.y) * k};
    }

    switch (mode) {
        case WIHK_ROT_NORMAL:  // pitch only, like the source writing present.x
            lastRot = outRot;
            sharedBodyYaw = bodyYawOn.load() ? outRot.y : sharedBodyYaw;
            publish(true, outRot.x, outRot.y, outRot.y, sharedBodyYaw, false);
            return;
        case WIHK_ROT_STRAFE:
            lastRot = outRot;
            sharedBodyYaw = bodyYawOn.load() ? outRot.y : sharedBodyYaw;
            publish(true, outRot.x, outRot.y, outRot.y, sharedBodyYaw, true);
            return;
        case WIHK_ROT_EDGE: {
            const float a = orbitAngle * kWihkDeg2Rad;
            const float cx = (bb.lower.x + bb.upper.x) * 0.5f, cy = (bb.lower.y + bb.upper.y) * 0.5f, cz = (bb.lower.z + bb.upper.z) * 0.5f;
            const float hx = (bb.upper.x - bb.lower.x) * 0.5f, hz = (bb.upper.z - bb.lower.z) * 0.5f;
            GaxV3 p{std::clamp(std::cos(a) * hx + cx, bb.lower.x, bb.upper.x), cy, std::clamp(std::sin(a) * hz + cz, bb.lower.z, bb.upper.z)};
            outRot = wrapClamp(lookAt(origin, p));
            lastRot = outRot;
            sharedBodyYaw = bodyYawOn.load() ? outRot.y : sharedBodyYaw;
            publish(true, outRot.x, outRot.y, outRot.y, sharedBodyYaw, true);
            return;
        }
        case WIHK_ROT_SMOOTH: {
            auto smoothNow = std::chrono::steady_clock::now();
            static std::chrono::steady_clock::time_point lastSmoothTime{};
            const float dt = lastSmoothTime == std::chrono::steady_clock::time_point{} ? 1.0f / 60.0f : std::chrono::duration<float>(smoothNow - lastSmoothTime).count();
            lastSmoothTime = smoothNow;
            outRot = wrapClamp(curve(lastRot, aimRot, dt));
            lastRot = outRot;
            sharedBodyYaw = bodyYawOn.load() ? outRot.y : sharedBodyYaw;
            publish(true, outRot.x, outRot.y, outRot.y, sharedBodyYaw, true);
            return;
        }
        case WIHK_ROT_SNAP: {
            const float dp = aimRot.x - lastRot.x;
            const float dy = wrap180(aimRot.y - lastRot.y);
            const float dpow = std::sqrt(dp * dp + dy * dy);
            const float k = dpow > snapThreshold.load() ? std::min(snapSpeed.load() / 100.0f, 1.0f) : smoot.load() / 100.0f;
            outRot = wrapClamp(GaxRot{lastRot.x + dp * k, lastRot.y + dy * k});
            lastRot = outRot;
            sharedBodyYaw = bodyYawOn.load() ? outRot.y : sharedBodyYaw;
            publish(true, outRot.x, outRot.y, outRot.y, sharedBodyYaw, true);
            return;
        }
        case WIHK_ROT_PITCH:
        case WIHK_ROT_BRYANPITCH: {
            const float ease = wrap180(outRot.y - bodyEase);
            bodyEase = wrap180(bodyEase + ease * (mode == WIHK_ROT_PITCH ? 0.15f : 0.05f));
            sharedBodyYaw = bodyEase;
            lastRot = outRot;
            publish(true, outRot.x, outRot.y, outRot.y, bodyEase, true);
            return;
        }
        default:  // NONE: camera untouched
            lastRot = outRot;
            return;
    }
}

// ---------------------------------------------------------- application
static void applyLocal(LocalPlayer* player) {
    auto p = current();
    if (!p.active || !player) return;
    player->setRotationX(p.pitch);
    if (p.applyYaw) player->setRotationY(p.yaw);
    player->setYHeadRot(p.head);
    player->setYBodyRotation(p.body);
}
static void applyPacket(void* packet) {
    auto p = current();
    if (!p.active || !packet) return;
    std::memcpy(reinterpret_cast<char*>(packet) + 0x2c, &p.pitch, 4);
    std::memcpy(reinterpret_cast<char*>(packet) + 0x30, &p.yaw, 4);
    std::memcpy(reinterpret_cast<char*>(packet) + 0x40, &p.head, 4);
}

// ------------------------------------------------------------- drawing
inline void drawRing(ImDrawList* draw_list, vec3_t cameraPos, glm::vec2 axisFov, glm::mat4 viewMatrix) {
    GaxBox box;
    {
        std::lock_guard<std::mutex> guard(ringMutex);
        if (!ringActive || !ring.load()) return;
        box = ringBox;
    }
    glm::vec3 cam(cameraPos.x, cameraPos.y, cameraPos.z);
    glm::vec2 displaySize((float)screenWidth, (float)screenHeight);
    const float h = box.upper.y - box.lower.y;
    const float time = (float)astral_world_render::nowSeconds();
    const float y = box.lower.y + h * (0.5f - 0.5f * std::cos(time * 2.4f));
    const float r = std::max(box.upper.x - box.lower.x, box.upper.z - box.lower.z) * 0.7f + 0.15f;
    const float cx = (box.lower.x + box.upper.x) * 0.5f;
    const float cz = (box.lower.z + box.upper.z) * 0.5f;
    ImU32 color = IM_COL32((int)(ringColor[0] * 255.0f), (int)(ringColor[1] * 255.0f), (int)(ringColor[2] * 255.0f), (int)(ringColor[3] * 255.0f));
    constexpr int segs = 48;
    for (int i = 0; i < segs; ++i) {
        const float a = (float)i * 6.2831853f / segs, b = (float)(i + 1) * 6.2831853f / segs;
        astral_world_render::drawWorldLine(draw_list, glm::vec3(cx + std::cos(a) * r, y, cz + std::sin(a) * r), glm::vec3(cx + std::cos(b) * r, y, cz + std::sin(b) * r), color, 2.0f, cam, axisFov, displaySize, viewMatrix);
    }
}

// ------------------------------------------------------------------ UI
static void ui() {
    bool b = enabled.load();
    if (ImGui::Checkbox("WIHK KillAura", &b)) enabled.store(b);
    astral_desc("Separate aura from NIBIRU. Never runs with the Gatyo aura.");
    int mode = rotations.load();
    if (ImGui::Combo("Rotations", &mode, kWihkRotNames, WIHK_ROT_COUNT)) rotations.store(std::clamp(mode, 0, WIHK_ROT_COUNT - 1));
    astral_desc("Rotation engine (Normal, Smooth, Edge, Snap, pitch...).");
    int meta = metaRots.load();
    if (ImGui::Combo("MetaRots", &meta, kWihkMetaRotNames, WIHK_META_COUNT)) metaRots.store(std::clamp(meta, 0, WIHK_META_COUNT - 1));
    astral_desc("Rotation style modifier layered on top.");
    float r = range.load();
    if (ImGui::SliderFloat("Range##wihk", &r, 3.0f, 100.0f, "%.1f blocks")) range.store(r);
    astral_desc("Max distance to acquire targets.");
    float wallR = wallRange.load();
    if (ImGui::SliderFloat("WallRange", &wallR, 0.0f, 40.0f, "%.1f blocks")) wallRange.store(wallR);
    astral_desc("Attack through walls up to this range.");
    int a = aps.load();
    if (ImGui::SliderInt("APS", &a, 1, 50)) aps.store(std::clamp(a, 1, 50));
    astral_desc("Attacks per second.");
    int yoff = yOffset.load();
    if (ImGui::SliderInt("Y Offset", &yoff, 0, 30)) yOffset.store(std::clamp(yoff, 0, 30));
    astral_desc("Aims this many tenths above the feet.");
    int ap = aimPos.load();
    if (ImGui::Combo("AimPos", &ap, kWihkAimNames, WIHK_AIM_COUNT)) aimPos.store(std::clamp(ap, 0, WIHK_AIM_COUNT - 1));
    astral_desc("Body part to aim at.");
    b = bodyYawOn.load();
    if (ImGui::Checkbox("Body Yaw", &b)) bodyYawOn.store(b);
    astral_desc("Swing your body with the aim.");

    b = randomize.load();
    if (ImGui::Checkbox("Randomize", &b)) randomize.store(b);
    astral_desc("Jitter the aim by a random offset.");
    if (randomize.load()) {
        float v = minX.load();
        if (ImGui::SliderFloat("Min X", &v, -20.0f, 30.0f, "%.1f")) minX.store(v);
        astral_desc("Smallest sideways aim offset.");
        v = maxX.load();
        if (ImGui::SliderFloat("Max X", &v, -20.0f, 30.0f, "%.1f")) maxX.store(v);
        astral_desc("Biggest sideways aim offset.");
        v = minY.load();
        if (ImGui::SliderFloat("Min Y", &v, -20.0f, 30.0f, "%.1f")) minY.store(v);
        astral_desc("Smallest vertical aim offset.");
        v = maxY.load();
        if (ImGui::SliderFloat("Max Y", &v, -20.0f, 30.0f, "%.1f")) maxY.store(v);
        astral_desc("Biggest vertical aim offset.");
    }

    int ht = hitType.load();
    if (ImGui::Combo("HitType", &ht, kWihkHitTypeNames, 2)) hitType.store(std::clamp(ht, 0, 1));
    astral_desc("Attack one target or several at once.");
    int pk = packets.load();
    if (ImGui::SliderInt("Packets", &pk, 1, 20)) packets.store(std::clamp(pk, 1, 20));
    astral_desc("Attack packets per swing.");
    int hc = hitChance.load();
    if (ImGui::SliderInt("HitChance", &hc, 0, 100)) hitChance.store(std::clamp(hc, 0, 100));
    astral_desc("Percent chance a swing is sent.");
    int ha = hitAttempts.load();
    if (ImGui::SliderInt("Hit Attempts", &ha, 1, 20)) hitAttempts.store(std::clamp(ha, 1, 20));
    astral_desc("Swings per target per attack cycle.");
    int wp = weapon.load();
    if (ImGui::Combo("Weapon", &wp, kWihkWeaponNames, 3)) weapon.store(std::clamp(wp, 0, 2));
    astral_desc("Off / switch to best weapon / spoof.");
#ifdef ASTRAL_COMBAT_LAB
    {
        bool es = eatStop.load();
        if (ImGui::Checkbox("EatStop", &es)) eatStop.store(es);
        astral_desc("Pause swings while eating golden apples.");
    }
#endif
    b = mobs.load();
    if (ImGui::Checkbox("Mobs", &b)) mobs.store(b);
    astral_desc("Also attack mobs (crystals excluded).");

    b = ring.load();
    if (ImGui::Checkbox("Render", &b)) ring.store(b);
    astral_desc("Draw a range ring around you.");
    if (ring.load()) ImGui::ColorEdit4("Ring Color", ringColor, ImGuiColorEditFlags_NoInputs);
    if (ring.load()) astral_desc("Range ring color.");

    b = orbit.load();
    if (ImGui::Checkbox("RotationRange", &b)) orbit.store(b);
    astral_desc("Aim at an orbit point behind the target instead.");
    if (orbit.load()) {
        float v = orbitRange.load();
        if (ImGui::SliderFloat("Rotation Range", &v, 0.5f, 10.0f, "%.1f")) orbitRange.store(v);
        astral_desc("Distance where the orbit aim takes over.");
    }
    int wr = wihkRots.load();
    if (ImGui::Combo("WIHK Rots", &wr, kWihkModeNames, 4)) wihkRots.store(std::clamp(wr, 0, 3));
    astral_desc("Evasive rotations to dodge counter-strafe.");
    if (wihkRots.load() != 0) {
        float v = intensity.load();
        if (ImGui::SliderFloat("Intensity", &v, 0.5f, 5.0f, "%.1f")) intensity.store(v);
        astral_desc("Strength of the evasive rotations.");
    }
    int d = delay.load();
    if (ImGui::SliderInt("Delay", &d, 5, 20)) delay.store(std::clamp(d, 5, 20));
    astral_desc("Ticks between attacks.");
    float sm = smoot.load();
    if (ImGui::SliderFloat("Smoot", &sm, 0.0f, 100.0f, "%.0f%%")) smoot.store(sm);
    astral_desc("How smoothly the aim moves.");
    if (rotations.load() == WIHK_ROT_SMOOTH) {
        int smMode = smoothMode.load();
        const char* kSmoothModes[4] = {"Linear", "Bezier", "Exponential", "Sine"};
        if (ImGui::Combo("Smooth Mode", &smMode, kSmoothModes, 4)) smoothMode.store(std::clamp(smMode, 0, 3));
        astral_desc("Smoothing curve used.");
        float v = smoothSpeed.load();
        if (ImGui::SliderFloat("Smooth Speed", &v, 1.0f, 20.0f, "%.1f")) smoothSpeed.store(v);
        astral_desc("Smoothing speed.");
        if (smoothMode.load() == 1) { float t = bezierTension.load(); if (ImGui::SliderFloat("Bezier Tension", &t, 0.1f, 1.0f, "%.2f")) bezierTension.store(t); }
        if (smoothMode.load() == 1) astral_desc("How tight the Bezier curve is.");
    }
    if (rotations.load() == WIHK_ROT_SNAP) {
        float v = snapThreshold.load();
        if (ImGui::SliderFloat("Snap Threshold", &v, 5.0f, 40.0f, "%.0f")) snapThreshold.store(v);
        astral_desc("Error that triggers a snap.");
        v = snapSpeed.load();
        if (ImGui::SliderFloat("Snap Speed", &v, 50.0f, 200.0f, "%.0f")) snapSpeed.store(v);
        astral_desc("Speed of the snap correction.");
    }

    b = spawnDelay.load();
    if (ImGui::Checkbox("Spawn Delay", &b)) spawnDelay.store(b);
    astral_desc("Extra delay right after spawning.");
    if (spawnDelay.load()) {
        int v = spawnDelayMs.load();
        if (ImGui::SliderInt("Spawn Delay MS", &v, 100, 2000, "%d ms")) spawnDelayMs.store(std::clamp(v, 100, 2000));
        astral_desc("How long spawn delay lasts.");
    }

    ImGui::TextWrapped("WIHK KillAura: a separate aura ported from NIBIRU's KillauraWIHK. It never runs together with the Gatyo KillAura - while that module is on, WIHK stays inert. WallRange uses a coarse line check (any solid block on the line blocks the target beyond WallRange). EatStop pauses swings and rotations while you are eating (golden/enchanted golden apples, armed from the Use Item On hook). Do not stack swings on the same target as another attack module.");
}

}  // namespace astral_wihk_aura
