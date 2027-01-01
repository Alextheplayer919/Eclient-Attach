#pragma once
// Astral embedded combat sounds — Totem, Crystals, Hit and Kill.
// Ported from the CustomSounds module (the attached PopSounds (2).cpp),
// which decodes embedded clips to PCM with dr_wav / dr_mp3 / stb_vorbis and
// plays them through an AAudio worker thread.
//
// Documented adaptations to this codebase (everything else is verbatim):
//   - Triggers arrive through the same deduped hooks the pop counter uses
//     (gatyo_pop.h): ActorEvent 65 (totem) queues the totem sound, 2 (hurt)
//     the hit sound, 3 (death) the kill sound; the SoundTotemUsed (1052)
//     sound-only level event is swallowed while the module is enabled so the
//     vanilla pop never plays. LevelSoundEvent is NOT correlated: we have no
//     verified offset for that handler, so crystal explosions are attributed
//     by runtime id — a type-71 actor we attacked within 1000 ms that then
//     reports ActorEvent 3.
//   - Position/Vec3 tracking and the per-tick actor scan were dropped
//     together with the LevelSoundEvent correlation (no consumers).
//   - Native actor reads go through readableRange() via process_vm_readv,
//     exactly as attached; the runtime id comes from the offset verified in
//     this repo (0xC938058) and the type from Actor::getEntityTypeId().
//   - Sounds are embedded at build time (tools/gen-embedded-sounds.py from
//     astral-adapter/sounds/ -> EmbeddedSounds.h). OGG must be Vorbis and
//     sounds mono or stereo; the format is sniffed from the first bytes.
//   - Requires the popSound* globals injected into variables.h
//     (astral_adapter_popsound block, included earlier in main.cpp).
//   - Settings previews bypass the module toggle (they must always play).
//   - arm64/Android only: everywhere else all functions are no-ops so the
//     host unit tests still build.

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iterator>
#include <mutex>
#include <system_error>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace astral_custom_sounds {

#if defined(__ANDROID__) && defined(__aarch64__)
#define ASTRAL_CUSTOM_SOUNDS_ENGINE 1
#include "EmbeddedSounds.h"
#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"
#include <aaudio/AAudio.h>
#include <android/log.h>
#define CS_LOG(...) __android_log_print(ANDROID_LOG_INFO, "AstralCustomSounds", __VA_ARGS__)
#else
#define CS_LOG(...) do { } while (0)
#endif

static const char* const kSoundNames[] = {"None", "poof", "lolz", "totem_pop", "use_totem"};
static const int kSoundCount = sizeof(kSoundNames) / sizeof(kSoundNames[0]);

#if defined(__aarch64__)
namespace CSOffsets {
	enum : uintptr_t {
		GameModeAttack = 0xCCC075C,  // GameMode::_attack (arm64) — the attack choke point
		ActorGetRuntimeID = 0xC938058,  // Actor::getRuntimeID() — same offset as the combat-lab suite uses
	};
}  // namespace CSOffsets
#endif

static constexpr uint64_t kTargetTtlMs = 5000;   // how long an attacked target stays tracked
static constexpr uint64_t kCrystalTtlMs = 1000;  // crystal explosion window after an attack
static constexpr uint64_t kHitDedupMs = 200;     // min ms between hit sounds for the same target
static constexpr uint64_t kTotemMergeMs = 200;   // actor event vs. vanilla level sound merge
static const size_t kTargetsMax = 128;
static const size_t kCrystalsMax = 64;

struct Target {
	uint64_t id;
	uint64_t attackedAt;
	uint64_t lastHitAt = 0;
	uint64_t lastDeathAt = 0;
};
struct CrystalSeen { uint64_t id; uint64_t seenAt; };

static std::mutex stateMutex;
static std::deque<Target> targets;
static std::deque<CrystalSeen> crystalTargets;
static uint64_t lastTotemActorAt = 0;

static uint64_t nowMs() {
	return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count();
}

// popSound (module row toggle) lives in variables.h.
static bool Enabled() { return popSound; }

// Android has no SEH. Ask the kernel to copy the bytes instead: a bad
// address returns an error rather than raising SIGSEGV.
// (Copied verbatim from the attached module.)
static bool readableRange(const void* address, size_t bytes) {
	if (!address || bytes > 0x300) return false;
	char scratch[0x300];
	// Drop the arm64 pointer tag, which the kernel may reject here.
	const uintptr_t clean = reinterpret_cast<uintptr_t>(address) & 0x00FFFFFFFFFFFFFFULL;
	iovec local{ scratch, bytes };
	iovec remote{ reinterpret_cast<void*>(clean), bytes };
	return syscall(__NR_process_vm_readv, getpid(), &local, 1, &remote, 1, 0) == static_cast<long>(bytes);
}

#if defined(ASTRAL_CUSTOM_SOUNDS_ENGINE)

// ---- Embedded sound engine (ported verbatim; class members became namespace
// ---- statics and logF became CS_LOG) ----

// Read native actors only on the game thread, and keep no actor pointers in state.
static bool readActor(Actor* actor, uint64_t* id, int* type) {
	if (!actor) return false;
	if (reinterpret_cast<uintptr_t>(actor) < 0x10000) return false;
	// The SDK read 0x300 from the Windows layout; on arm64 we keep the same
	// window — it covers the vtable and the leading members.
	if (!readableRange(actor, 0x300)) return false;
	*id = ((uint64_t (*)(void*))getAbsoluteAddress(MineLib, CSOffsets::ActorGetRuntimeID))(actor);
	if (type) *type = actor->getEntityTypeId();
	return *id != 0;
}

// Every format ends up as interleaved 16-bit PCM.
struct Pcm {
	std::vector<int16_t> samples;
	int32_t frames = 0, rate = 0, channels = 0;
};
Pcm decodedSounds[std::size(kEmbeddedSounds)];

// Format is detected from the file's first bytes, not its name.
Pcm decodeSound(const unsigned char* data, size_t size) {
	Pcm pcm;
	if (!data || size < 12) return pcm;
	int16_t* out = nullptr;
	unsigned int channels = 0, rate = 0;
	uint64_t frames = 0;
	void (*release)(void*) = nullptr;
	if (!memcmp(data, "RIFF", 4)) {
		drwav_uint64 count = 0;
		out = drwav_open_memory_and_read_pcm_frames_s16(data, size, &channels, &rate, &count, nullptr);
		frames = count;
		release = [](void* p) { drwav_free(p, nullptr); };
	} else if (!memcmp(data, "OggS", 4)) { // Vorbis only, not Opus
		int oggChannels = 0, oggRate = 0;
		const int count = stb_vorbis_decode_memory(data, static_cast<int>(size), &oggChannels, &oggRate, &out);
		if (count > 0) { frames = count; channels = oggChannels; rate = oggRate; }
		release = [](void* p) { free(p); };
	} else {
		drmp3_config config{};
		drmp3_uint64 count = 0;
		out = drmp3_open_memory_and_read_pcm_frames_s16(data, size, &config, &count, nullptr);
		frames = count;
		channels = config.channels;
		rate = config.sampleRate;
		release = [](void* p) { drmp3_free(p, nullptr); };
	}
	if (out && frames && rate >= 100 && (channels == 1 || channels == 2)) {
		pcm.samples.assign(out, out + frames * channels);
		pcm.frames = static_cast<int32_t>(frames);
		pcm.rate = static_cast<int32_t>(rate);
		pcm.channels = static_cast<int32_t>(channels);
	}
	if (out) release(out);
	return pcm;
}

AAudioStream* openStream(const Pcm& wav) {
	AAudioStreamBuilder* builder = nullptr;
	if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) return nullptr;
	AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
	AAudioStreamBuilder_setSampleRate(builder, wav.rate);
	AAudioStreamBuilder_setChannelCount(builder, wav.channels);
	AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
	AAudioStream* stream = nullptr;
	const aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &stream);
	AAudioStreamBuilder_delete(builder);
	if (result != AAUDIO_OK) return nullptr;
	if (AAudioStream_requestStart(stream) != AAUDIO_OK) {
		AAudioStream_close(stream);
		return nullptr;
	}
	return stream;
}

const Pcm* soundData[std::size(kEmbeddedSounds)] = {};
std::thread audioThread;
std::mutex audioMutex;
std::condition_variable audioReady;
volatile bool audioStopping = true;
int pendingSound = 0;

void audioWorker() {
	AAudioStream* stream = nullptr;
	const Pcm silence;
	const Pcm* wav = &silence;
	int32_t position = 0, streamRate = 0, streamChannels = 0;
	const auto closeStream = [&stream] {
		if (!stream) return;
		AAudioStream_requestStop(stream);
		AAudioStream_close(stream);
		stream = nullptr;
	};
	for (;;) {
		const void* data = nullptr;
		{
			std::unique_lock<std::mutex> lock(audioMutex);
			const auto wake = [] { return audioStopping || pendingSound != 0; };
			if (position >= wav->frames) {
				// Idle: release the device after a few seconds to save battery.
				if (!audioReady.wait_for(lock, std::chrono::seconds(3), wake)) {
					closeStream();
					audioReady.wait(lock, wake);
				}
			}
			if (audioStopping) break;
			if (pendingSound != 0) {
				data = soundData[pendingSound];
				pendingSound = 0;
			}
		}
		if (data) { // A new sound replaces the one still playing.
			wav = static_cast<const Pcm*>(data);
			position = 0;
			if (stream && (wav->rate != streamRate || wav->channels != streamChannels)) closeStream();
			if (!stream) {
				stream = openStream(*wav);
				streamRate = wav->rate;
				streamChannels = wav->channels;
			}
		}
		if (!stream) {
			wav = &silence;
			position = 0;
			CS_LOG("Failed to play embedded sound");
			continue;
		}
		// Write about 10 ms at a time so a newer sound can cut in.
		const int32_t count = std::min(wav->frames - position, wav->rate / 100);
		const aaudio_result_t written = AAudioStream_write(
			stream, wav->samples.data() + static_cast<size_t>(position) * wav->channels, count, 100000000LL);
		if (written < 0) { // e.g. headphones unplugged
			closeStream();
			position = wav->frames;
		} else {
			position += written;
		}
	}
	closeStream();
}

#endif  // ASTRAL_CUSTOM_SOUNDS_ENGINE

// ---- Public API ----

static bool queueSound(int selection) {
#if defined(ASTRAL_CUSTOM_SOUNDS_ENGINE)
	if (selection <= 0 || selection >= kSoundCount) return false;
	std::lock_guard<std::mutex> lock(audioMutex);
	if (!audioThread.joinable() || audioStopping || !soundData[selection]) return false;
	// Coalesce bursts into the latest event; never build a delayed sound backlog.
	pendingSound = selection;
	audioReady.notify_one();
	return true;
#else
	(void)selection;
	return false;
#endif
}

static bool canPlaySound(int selection) {
#if defined(ASTRAL_CUSTOM_SOUNDS_ENGINE)
	if (selection <= 0 || selection >= kSoundCount) return false;
	std::lock_guard<std::mutex> lock(audioMutex);
	return audioThread.joinable() && !audioStopping && soundData[selection];
#else
	(void)selection;
	return false;
#endif
}

// Port of CustomSounds::playTotemSound (totem pops). Totem = popSoundTotem.
static bool playTotemSound(bool actorEvent) {
	std::lock_guard<std::mutex> lock(stateMutex);
	const uint64_t now = nowMs();
	// Each actor event is a new pop. A following level sound event is only
	// its vanilla audio counterpart, so suppress it without restarting again.
	if (!actorEvent && lastTotemActorAt && now - lastTotemActorAt <= kTotemMergeMs)
		return canPlaySound(popSoundTotem);
	if (!queueSound(popSoundTotem)) return false;
	if (actorEvent) lastTotemActorAt = now;
	return true;
}

// Attack choke point (GameMode::_attack). Port of CustomSounds::onAttack.
// Tracks the target for hurt/death correlation and type-71 actors for the
// crystal explosion sound. Keeps no actor pointers in state.
static void NoteAttackActor(Actor* actor) {
#if defined(ASTRAL_CUSTOM_SOUNDS_ENGINE)
	if (popSoundHit == 0 && popSoundKill == 0 && popSoundCrystals == 0) return;
	uint64_t id = 0;
	int type = 0;
	if (!readActor(actor, &id, &type)) return;
	const uint64_t now = nowMs();
	std::lock_guard<std::mutex> lock(stateMutex);
	if (type == 71) { // ender crystal: the explosion may follow within a tick
		if (crystalTargets.size() >= kCrystalsMax) crystalTargets.pop_front();
		crystalTargets.push_back({ id, now });
		return;
	}
	while (!targets.empty() && now - targets.front().attackedAt > kTargetTtlMs)
		targets.pop_front();
	for (auto& target : targets) {
		if (target.id == id) {
			target.attackedAt = now;
			return;
		}
	}
	if (targets.size() >= kTargetsMax) targets.pop_front();
	targets.push_back({ id, now, 0, 0 });
#else
	(void)actor;
#endif
}

// ActorEvent packet: 2 = hurt, 3 = death. Port of the onRecievePacket actor
// branch (without the level sound correlation, which needs an offset we do
// not have). Returns true when a sound was queued.
static bool onActorEvent(uint32_t eventId, uint64_t runtimeId) {
	if (eventId != 2u && eventId != 3u) return false;
	int selected = 0;
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		const uint64_t now = nowMs();
		while (!targets.empty() && now - targets.front().attackedAt > kTargetTtlMs)
			targets.pop_front();
		for (auto& target : targets) {
			if (target.id != runtimeId || now - target.attackedAt > kTargetTtlMs) continue;
			if (eventId == 2u) {
				if (now - target.lastHitAt < kHitDedupMs) return false;
				selected = popSoundHit;
				target.lastHitAt = now;
			} else if (eventId == 3u && !target.lastDeathAt) {
				selected = popSoundKill;
				target.lastDeathAt = now;
			}
			break;
		}
		if (!selected && eventId == 3u) {  // crystal explosion: runtime-id correlation
			while (!crystalTargets.empty() && now - crystalTargets.front().seenAt > kCrystalTtlMs)
				crystalTargets.pop_front();
			bool consumed = false;
			for (size_t i = 0; i < crystalTargets.size(); ++i) {
				if (crystalTargets[i].id != runtimeId) continue;
				selected = popSoundCrystals;
				crystalTargets.erase(crystalTargets.begin() + i);  // consume once
				consumed = true;
				break;
			}
			(void)consumed;
		}
	}
	if (selected <= 0 || !Enabled()) return false;
	return queueSound(selected);
}

static bool NoteHurt(uint64_t runtimeId) { return onActorEvent(2u, runtimeId); }
static bool NoteDeath(uint64_t runtimeId) { return onActorEvent(3u, runtimeId); }

// Normal builds hook GameMode::_attack here (combat-lab builds forward from
// gatyo_fake's hook instead — installing two inline hooks on the same prologue
// would chain off an already-patched trampoline).
#if defined(__aarch64__) && !defined(ASTRAL_COMBAT_LAB)
static bool (*oldAttackForward)(void*, void*, bool) = nullptr;
static bool AttackHookForward(void* gm, void* target, bool arg) {
	NoteAttackActor((Actor*)target);
	return oldAttackForward ? oldAttackForward(gm, target, arg) : false;
}
#endif

// Totem entry points (gatyo_pop.h swallow channel and ActorEvent 65).
static bool TotemSound(bool actorEvent) {
	if (!Enabled()) return false;
	return playTotemSound(actorEvent);
}

// Settings-page previews: always play, so the buttons never sit silent.
static bool PreviewTotem() { return queueSound(popSoundTotem > 0 && popSoundTotem < kSoundCount ? popSoundTotem : 1); }
static bool PreviewCrystals() { return queueSound(popSoundCrystals > 0 && popSoundCrystals < kSoundCount ? popSoundCrystals : 1); }
static bool PreviewHit() { return queueSound(popSoundHit > 0 && popSoundHit < kSoundCount ? popSoundHit : 1); }
static bool PreviewKill() { return queueSound(popSoundKill > 0 && popSoundKill < kSoundCount ? popSoundKill : 1); }

// Decode the embedded clips once, then start the audio worker. Called from the
// same install site as the other module hooks.
static void InstallHooks() {
#if defined(__aarch64__) && !defined(ASTRAL_COMBAT_LAB)
	// Non-combat-lab builds own the attack hook here (combat-lab builds forward
	// from gatyo_fake's hook instead of double-hooking).
	static bool attackHooked = false;
	if (!attackHooked) {
		attackHooked = true;
		void* fn = (void*)getAbsoluteAddress(MineLib, CSOffsets::GameModeAttack);
		if (fn) A64HookFunction(fn, (void*)AttackHookForward, (void**)&oldAttackForward);
	}
#endif
#if defined(ASTRAL_CUSTOM_SOUNDS_ENGINE)
	static bool installed = false;
	if (installed) return;
	installed = true;
	for (int i = 1; i < (int)std::size(kEmbeddedSounds); ++i) {
		decodedSounds[i] = decodeSound(kEmbeddedSounds[i], kEmbeddedSizes[i]);
		soundData[i] = decodedSounds[i].frames ? &decodedSounds[i] : nullptr;
		if (!soundData[i]) CS_LOG("Slot %d failed to decode", i);
	}
	{
		std::lock_guard<std::mutex> lock(audioMutex);
		audioStopping = false;
	}
	try {
		audioThread = std::thread(&audioWorker);
		CS_LOG("Audio worker started");
	} catch (const std::system_error& error) {
		CS_LOG("Cannot start audio worker: %s", error.what());
	}
#endif
}

}  // namespace astral_custom_sounds
