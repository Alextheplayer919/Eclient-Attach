#pragma once
// Astral PopCounter, ported from the archived Gatyo source (popcounter_gatyo.h).
// Tracks totem pops and deaths from the two signals the game already receives:
//
//   - LevelEventPacket SoundTotemUsed (1052): the server broadcasts the totem
//     sound to everyone nearby with the position of whoever popped; it is
//     assigned to the closest active player.
//   - ActorEventPacket TALISMAN_ACTIVATE (65): the animation event, with the
//     exact runtime id. Deaths arrive as DEATH (3) the same way.
//
// A pop that arrives through both channels counts once (200 ms merge window).
// Deaths reset that player's counter. The handlers are hooked from the prepare
// script with A64HookFunction; on non-arm64 ABIs the tracking is a no-op.
//
// Local notices go through displayClientMessage. "Send pop/death message"
// options enqueue a real chat message through the chat send bridge (the text
// passes through the same outgoing TextPacket transform as any typed message).
#include "gatyo_chat.h"
#include <unordered_map>

namespace astral_pop {

static std::unordered_map<std::string, int> g_popCounts;  // name -> totems since their last death
static std::chrono::steady_clock::time_point g_popLastSoundAt{};  // shared with the level-event suppression path
static std::unordered_map<std::string, std::chrono::steady_clock::time_point> g_popLastSignal;
static const auto kPopSignalMerge = std::chrono::milliseconds(200);
static bool g_popOthersByActorEvent = false;
static size_t g_popMessageNext = 0, g_popDeathNext = 0;
static std::atomic<int> g_totalPops{0};

// hud_extras.h (included before this header in the client build) declares the
// Target HUD options; the totem/pops row there needs counts even with the Pop
// Counter module off.
inline bool PopTracking() {
	// astralTargetHudTotems is declared in hud_extras.h, processed earlier in the translation unit.
	return popCounter || astralTargetHudTotems;
}

inline void PopCounterReset() {
	g_popCounts.clear();
	g_popLastSignal.clear();
	g_popOthersByActorEvent = false;
	g_totalPops = 0;
}

inline bool PopIsFriend(const std::string& name) {
	return std::find(friendList.begin(), friendList.end(), name) != friendList.end();
}

inline const char* PopTotemWord(int pops) {
	return pops == 1 ? "totem" : "totems";
}

inline void PopShow(const std::string& text) {
	if (localPlayer) localPlayer->displayClientMessage(text, "");
}

// One of the list (random or in order), skipping empty entries.
static std::string PopPickMessage(const std::vector<std::string>& list, size_t& next) {
	std::lock_guard<std::mutex> lock(g_textMutex);
	std::vector<const std::string*> usable;
	for (const std::string& message : list) {
		if (!message.empty()) usable.push_back(&message);
	}
	if (usable.empty()) return "";
	size_t pick;
	if (popRandomMessage) {
		static std::mt19937 rng{std::random_device{}()};
		pick = std::uniform_int_distribution<size_t>(0, usable.size() - 1)(rng);
	} else {
		pick = next++ % usable.size();
	}
	return *usable[pick];
}

inline std::string PopFormat(std::string text, const std::string& name, int pops) {
	std::string clientName;
	{
		std::lock_guard<std::mutex> lock(g_textMutex);
		clientName = chatClientName.empty() ? "Astral" : chatClientName;
	}
	auto replaceAll = [&text](const std::string& from, const std::string& to) {
		for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) text.replace(at, from.size(), to);
	};
	replaceAll("$", "§");
	replaceAll("!clientname!", clientName);
	replaceAll("!player!", name);
	replaceAll("!pops!", std::to_string(pops));
	replaceAll("!totem!", PopTotemWord(pops));
	return text;
}

static void PopSendPublic(const std::vector<std::string>& list, size_t& next, const std::string& name, int pops) {
	std::string message = PopPickMessage(list, next);
	if (!message.empty()) astral_chat::QueueSend(PopFormat(message, name, pops));
}

// `allowPublic` false (a fake player) never writes to the server chat.
inline void PopCounterOnPop(const std::string& name, bool self, bool allowPublic = true) {
	if (name.empty()) return;
	if (!PopTracking()) return;  // popping without tracking: only the sound fires
	int pops = ++g_popCounts[name];
	g_totalPops++;
	if (self) {
		if (popCountSelf) PopShow("§6[!] §9You§f popped §b" + std::to_string(pops) + "§f " + PopTotemWord(pops) + ".");
		return;
	}
	if (PopIsFriend(name)) {
		if (popCountFriends) PopShow(std::string("§6[!] §9") + name + "§f popped §b" + std::to_string(pops) + "§f " + PopTotemWord(pops) + ".");
		return;
	}
	PopShow(std::string("§6[!] §c") + name + "§f popped §b" + std::to_string(pops) + "§f " + PopTotemWord(pops) + ".");
	if (popSendPop && allowPublic) PopSendPublic(popMessages, g_popMessageNext, name, pops);
}

inline void PopCounterOnDeath(const std::string& name, bool self, bool allowPublic = true) {
	auto it = g_popCounts.find(name);
	if (it == g_popCounts.end()) return;
	int pops = it->second;
	g_popCounts.erase(it);
	if (pops <= 0 || !PopTracking()) return;
	if (self) {
		if (popCountSelf) PopShow(std::string("§c[-] §9You§f died after popping §b") + std::to_string(pops) + "§f " + PopTotemWord(pops) + ".");
		return;
	}
	bool isFriend = PopIsFriend(name);
	PopShow(std::string(isFriend ? "§c[-] " : "§a[+] ") + (isFriend ? "§9" : "§c") + name + "§f died after popping §b" + std::to_string(pops) + "§f " + PopTotemWord(pops) + ".");
	if (!isFriend && popSendDeath && allowPublic) PopSendPublic(popDeathMessages, g_popDeathNext, name, pops);
}

inline int popsOf(const std::string& name) {
	auto it = g_popCounts.find(name);
	return it == g_popCounts.end() ? 0 : it->second;
}
inline int totalPops() { return g_totalPops.load(); }

#if defined(__aarch64__)
namespace GatyoPop {
	enum : uintptr_t {
		HandleActorEvent = 0x6DBAFB0,  // ClientNetworkHandler::handle(NetworkIdentifier const&, ActorEventPacket const&)
		HandleLevelEvent = 0x6DBB6C0,  // ClientNetworkHandler::handle(NetworkIdentifier const&, LevelEventPacket const&) (slot 0x198)
		LevelUsable = 0xD6B0C28,       // lo que ese handler comprueba del Level antes de buscar el actor
	};
	static const int kHandlerReady = 144;              // ClientNetworkHandler: bandera que el handler mira primero
	static const int kHandlerLevel = 160;              // ClientNetworkHandler -> Level*
	static const int kLevelGetRuntimeEntity = 0x1E8;   // vtable de Level: getRuntimeEntity(ActorRuntimeID, bool)
	static const int kPacketRuntimeId = 48;            // ActorEventPacket: runtime id del actor
	static const int kPacketEvent = 56;                // ActorEventPacket: ActorEvent (uint8)
	static const uint8_t kEventDeath = 3;
	static const uint8_t kEventTotem = 65;             // TALISMAN_ACTIVATE
	static const int kTypePlayer = 319;                // getEntityTypeId() de un jugador
	static const int kLevelPacketEvent = 44;           // LevelEventPacket: LevelEvent (int)
	static const int kLevelPacketPos = 48;             // LevelEventPacket: posicion (vec3)
	static const int kLevelEventTotemSound = 1052;     // SoundTotemUsed
	static const float kTotemSoundRadius = 4.0f;       // bloques del sonido al jugador
	static const float kPlayerEyeHeight = 1.62f;       // getPosition() de un jugador esta a la altura de los ojos
}

// Shared timer so the attribution path and the level-event suppression path
// each play the custom clip exactly once per totem activation. The SoundPool
// clip plays at full volume, so it cannot be distance-faded like the vanilla one.
static bool PopSoundFresh() {
	auto now = std::chrono::steady_clock::now();
	if (now - g_popLastSoundAt < kPopSignalMerge) return false;
	g_popLastSoundAt = now;
	return true;
}
static void PopSoundPlay() {
	if (astral_popsound::Enabled() && PopSoundFresh()) astral_popsound::PlayPop();
}

// A pop that arrived from the server (sound or ActorEvent).
static void PopCounterOnNetPop(const std::string& name, bool self, bool allowPublic) {
	auto now = std::chrono::steady_clock::now();
	auto last = g_popLastSignal.find(name);
	if (last != g_popLastSignal.end() && now - last->second < kPopSignalMerge) {
		// Same pop already attributed: still take the sound slot if the custom sound is on.
		PopSoundPlay();
		return;
	}
	g_popLastSignal[name] = now;
	PopSoundPlay();
	PopCounterOnPop(name, self, allowPublic);
}

// Lo que el handler del juego comprueba antes de procesar el paquete.
static bool PopHandlerReady(char* handler) {
	uint8_t* ready = *(uint8_t**)(handler + GatyoPop::kHandlerReady);
	void* level = *(void**)(handler + GatyoPop::kHandlerLevel);
	if (!ready || !*ready || !level) return false;
	static auto usable = (bool (*)(void*))getAbsoluteAddress(MineLib, GatyoPop::LevelUsable);
	return usable(level);
}

static void PopCounterOnActorEvent(char* handler, char* packet) {
	uint8_t event = *(uint8_t*)(packet + GatyoPop::kPacketEvent);
	uint64_t runtimeId = *(uint64_t*)(packet + GatyoPop::kPacketRuntimeId);
	// Custom combat sounds: 2 = entity hurt. The actor event is the same channel
	// the counter uses for totems/deaths, so it inherits the same deduped hook.
	if (event == 2) { astral_custom_sounds::NoteHurt(runtimeId); return; }
	if (event != GatyoPop::kEventTotem && event != GatyoPop::kEventDeath) return;
	if (!PopHandlerReady(handler)) return;
	void* level = *(void**)(handler + GatyoPop::kHandlerLevel);
	typedef Actor* (*GetRuntimeEntity)(void*, uint64_t, bool);
	GetRuntimeEntity getEntity = (*(GetRuntimeEntity**)level)[GatyoPop::kLevelGetRuntimeEntity / 8];
	Actor* actor = getEntity(level, runtimeId, false);
	bool player = actor && actor->getEntityTypeId() == GatyoPop::kTypePlayer;
	if (!player) return;
	std::string name = ((Player*)actor)->getName();
	bool self = actor == (Actor*)localPlayer;
	if (event == GatyoPop::kEventTotem && !self) g_popOthersByActorEvent = true;
	if (event == GatyoPop::kEventTotem) PopCounterOnNetPop(name, self, true);
	else PopCounterOnDeath(name, self, true);
}

// The sound arrives with the position of whoever popped (feet or eyes, depending
// on the server): the player whose body is closest wins. If the server already
// sends the ActorEvent for other players, that path is exact and this one turns off.
static void PopCounterOnLevelEvent(char* handler, char* packet) {
	if (*(int*)(packet + GatyoPop::kLevelPacketEvent) != GatyoPop::kLevelEventTotemSound) return;
	if (g_popOthersByActorEvent || !localPlayer || !PopHandlerReady(handler)) return;
	vec3_t at = *(vec3_t*)(packet + GatyoPop::kLevelPacketPos);
	if (at.x == 0.0f && at.y == 0.0f && at.z == 0.0f) return;  // the original ignores these too
	Level* level = localPlayer->getLevel();
	GameplayUserManager* users = level ? level->getGameplayUserManager() : nullptr;
	if (!users) return;
	Player* best = nullptr;
	float bestDist = GatyoPop::kTotemSoundRadius * GatyoPop::kTotemSoundRadius;
	users->forEachActivePlayer([&](Player& player) {
		vec3_t* eye = player.getPosition();
		if (!eye) return true;
		float dx = eye->x - at.x, dz = eye->z - at.z;
		float dy = std::clamp(at.y, eye->y - GatyoPop::kPlayerEyeHeight, eye->y) - at.y;
		float dist = dx * dx + dy * dy + dz * dz;
		if (dist < bestDist) {
			bestDist = dist;
			best = &player;
		}
		return true;
	}, true);
	if (!best) return;
	std::string name = best->getName();
	PopCounterOnNetPop(name, best == (Player*)localPlayer, true);
}

void (*old_HandleActorEvent)(void* handler, void* source, void* packet);
void HandleActorEvent(void* handler, void* source, void* packet) {
	// Before the original: the actor still exists and its death is unprocessed.
	if (!panic && (PopTracking() || astral_popsound::Enabled())) PopCounterOnActorEvent((char*)handler, (char*)packet);
	old_HandleActorEvent(handler, source, packet);
}

void (*old_HandleLevelEvent)(void* handler, void* source, void* packet);
void HandleLevelEvent(void* handler, void* source, void* packet) {
	bool totemSound = !panic && *(int*)((char*)packet + GatyoPop::kLevelPacketEvent) == GatyoPop::kLevelEventTotemSound;
	if (!panic && (PopTracking() || astral_popsound::Enabled())) PopCounterOnLevelEvent((char*)handler, (char*)packet);
	if (totemSound && astral_popsound::Enabled()) {
		// The Pop Sound module replaces the vanilla totem pop; swallow the level event so
		// the original sound is never heard while the module is enabled. Every other
		// level event is passed on to the game untouched.
		PopSoundPlay();
		return;
	}
	old_HandleLevelEvent(handler, source, packet);
}

static void InstallPopHooks() {
	A64HookFunction((void*)getAbsoluteAddress(MineLib, GatyoPop::HandleActorEvent), (void*)HandleActorEvent, (void**)&old_HandleActorEvent);
	A64HookFunction((void*)getAbsoluteAddress(MineLib, GatyoPop::HandleLevelEvent), (void*)HandleLevelEvent, (void**)&old_HandleLevelEvent);
}
#else
static void InstallPopHooks() {}
#endif

static void InstallHooks() {
	astral_chat::InstallTextHook();
	InstallPopHooks();
}

}  // namespace astral_pop

namespace astral_pop {
// Settings panel for the PopCounter.
static astral_chat::PhraseListEditor g_popMessagesEditor, g_popDeathMessagesEditor;
#include "setting_desc.h"
static void ui() {
	bool on = popCounter;
	if (ImGui::Checkbox("Pop Counter", &on)) popCounter = on;
	astral_desc("Count totem pops on nearby players.");
	ImGui::TextWrapped("Counts how many totems each nearby player pops and tells you in chat; a message with the remaining totems is shown when they die.");
	ImGui::Checkbox("Count your own pops", &popCountSelf);
	astral_desc("Track your own pops too.");
	ImGui::Checkbox("Count friends", &popCountFriends);
	astral_desc("Track friends too.");
	ImGui::Checkbox("Send message on pop", &popSendPop); ImGui::SameLine();
	ImGui::Checkbox("Send message on death", &popSendDeath);
	astral_desc("Announce pops / deaths in chat.");
	if (popSendPop || popSendDeath) ImGui::Checkbox("Random message (otherwise in order)", &popRandomMessage);
	if (popSendPop || popSendDeath) astral_desc("Pick announcements randomly.");
	ImGui::TextDisabled("Keywords: $ for the section sign, !player!, !pops!, !totem!, !clientname!. One message per line.");
	if (popSendPop) g_popMessagesEditor.draw("Pop messages##popmsg", popMessages, "Reset pop messages", {"@!player! just popped !pops! !totem!"});
	if (popSendPop) astral_desc("Messages sent on each pop.");
	if (popSendDeath) g_popDeathMessagesEditor.draw("Death messages##popdeath", popDeathMessages, "Reset death messages", {"@!player! just died after popping !pops! !totem!"});
	if (popSendDeath) astral_desc("Messages sent on death.");
}
}
