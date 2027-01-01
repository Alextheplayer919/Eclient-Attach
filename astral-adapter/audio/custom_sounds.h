#pragma once
// Astral custom combat sounds, ported from the Windows "CustomSounds" module
// (message-2.txt): Totem and Hit categories only — Kill and Crystal are
// intentionally out of scope (they need packet-level kill/explode signals we
// do not have verified offsets for).
//
// How it maps to the Windows source:
//   - Module::onAttack           -> attack hook on GameMode::_attack (0xCCC075C,
//                                   arm64), which is what every aura call
//                                   (game->attack) funnels through, and where a
//                                   manual attack ends up too. Records the runtime
//                                   id of the attacked target for 5 s.
//   - Module::onRecievePacket    -> the existing HandleActorEvent hook in
//                                   gatyo_pop.h also forwards ActorEvent 2
//                                   (entity hurt) here; if the hurt entity is a
//                                   target we attacked within 5 s, the hit sound
//                                   plays (200 ms per-target dedup).
//   - LevelSoundEvent correlation (Hurt/Explode) is NOT wired: we have no
//                                   verified offset for the LevelSoundEventPacket
//                                   handler. The ActorEvent hurt signal is the
//                                   same channel the pop counter uses for deaths.
//
// Under ASTRAL_COMBAT_LAB the fake-player install() owns the GameMode::_attack
// hook (it swallows NPC attacks), so we do NOT hook it again there; gatyo_fake.h
// calls NoteAttackActor() directly instead. Everywhere else this file installs
// its own hook from astral_custom_sounds::InstallHooks().
//
// arm64 only. On every other ABI all functions compile to no-ops so the host
// unit tests still build.

#include <chrono>
#include <cstdint>
#include <deque>
#include <mutex>

#include "pop_sound.h"

namespace astral_custom_sounds {

#if defined(__aarch64__)
namespace CSOffsets {
	enum : uintptr_t {
		GameModeAttack = 0xCCC075C,  // GameMode::_attack (arm64) — the attack choke point
		ActorGetRuntimeID = 0xC938058,  // Actor::getRuntimeID() — same offset as the combat-lab suite uses
	};
	enum : uint8_t { kEventHurt = 2 };
	static uint64_t runtimeIdOf(void* actor) {
		if (!actor) return 0;
		return ((uint64_t (*)(void*))getAbsoluteAddress(MineLib, CSOffsets::ActorGetRuntimeID))(actor);
	}
}  // namespace CSOffsets
#endif

static constexpr uint64_t kHitTargetTtlMs = 5000;  // how long an attacked target stays tracked
static constexpr uint64_t kHitDedupMs = 200;       // min ms between hit sounds for the same target
static const size_t kHitTargetsMax = 64;

struct HitTarget {
	uint64_t id;
	uint64_t lastAttackAt;
	uint64_t lastHitSoundAt;
};

static std::mutex g_hitMutex;
static std::deque<HitTarget> g_hitTargets;

static uint64_t nowMs() {
	return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Attacked something: remember its runtime id. Called from the GameMode::_attack
// hook in normal builds, and from gatyo_fake's attack hook in combat-lab builds.
static void NoteAttackActor(void* actor) {
#if defined(__aarch64__)
	if (!astral_popsound::Enabled() || popSoundHit == 0) return;
	uint64_t id = CSOffsets::runtimeIdOf(actor);
	if (!id) return;
	uint64_t now = nowMs();
	std::lock_guard<std::mutex> lock(g_hitMutex);
	while (!g_hitTargets.empty() && now - g_hitTargets.front().lastAttackAt > kHitTargetTtlMs)
		g_hitTargets.pop_front();
	for (auto& t : g_hitTargets) {
		if (t.id == id) {
			t.lastAttackAt = now;
			return;
		}
	}
	if (g_hitTargets.size() >= kHitTargetsMax) g_hitTargets.pop_front();
	g_hitTargets.push_back({id, now, 0});
#else
	(void)actor;
#endif
}

// ActorEvent packet: entity was hurt (event 2). If it is a target we attacked
// within the TTL, play the picked hit sound. Returns true when it played.
static bool NoteHurt(uint64_t runtimeId) {
#if defined(__aarch64__)
	if (!astral_popsound::Enabled() || popSoundHit == 0 || runtimeId == 0) return false;
	uint64_t now = nowMs();
	std::lock_guard<std::mutex> lock(g_hitMutex);
	for (auto& t : g_hitTargets) {
		if (t.id != runtimeId) continue;
		if (now - t.lastAttackAt > kHitTargetTtlMs) return false;
		if (now - t.lastHitSoundAt < kHitDedupMs) return false;
		t.lastHitSoundAt = now;
		astral_popsound::PlayHit();
		return true;
	}
	return false;
#else
	(void)runtimeId;
	return false;
#endif
}

#if defined(__aarch64__) && !defined(ASTRAL_COMBAT_LAB)
static bool (*oldAttack)(void*, void*, bool) = nullptr;
static bool AttackHook(void* gm, void* target, bool arg) {
	NoteAttackActor(target);
	return oldAttack ? oldAttack(gm, target, arg) : false;
}
#endif

static void InstallHooks() {
#if defined(__aarch64__)
#ifdef ASTRAL_COMBAT_LAB
	// astral_combat_lab::install() owns the GameMode::_attack hook in this
	// build; gatyo_fake.h forwards to NoteAttackActor() instead.
	(void)0;
#else
	if (!oldAttack) {
		void* fn = (void*)getAbsoluteAddress(MineLib, CSOffsets::GameModeAttack);
		if (fn) A64HookFunction(fn, (void*)AttackHook, (void**)&oldAttack);
	}
#endif
#endif
}

}  // namespace astral_custom_sounds
