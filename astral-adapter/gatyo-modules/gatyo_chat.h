#pragma once
// Astral chat suite and PopCounter, ported from the archived Gatyo source
// (chat_gatyo.h, commands_gatyo.h, popcounter_gatyo.h). Two halves:
//
//   Send bridge   QueueSend/FlushSendQueue/ClearSendQueue. "/..." runs as a
//                 command; anything else is a real chat message, built with
//                 TextPacket::createChat and sent through the ClientInstance
//                 PacketSender (same path the game's chat screen uses). All
//                 sending happens on the game thread; callers enqueue.
//
//   Text hook     TextPacketWrite (slot 7 of the TextPacket vtable) rewrites
//                 outgoing chat messages (type 1) in place before the packet
//                 is serialized: green "> " prefix, small caps, decoration
//                 tags, client suffix, custom before/after phrases and a fake
//                 author name. Messages starting with '/' are left alone.
//
//   PopCounter    ClientNetworkHandler::handle for ActorEventPacket and
//                 LevelEventPacket (arm64). A totem pop is TALISMAN_ACTIVATE
//                 (65) or the SoundTotemUsed level event (1052); a death is
//                 DEATH (3) or a 0-health poll. Counts are kept per player
//                 and reset on death; local notices are shown with
//                 displayClientMessage; "send to server" options go through
//                 QueueSend and respect the selected message lists.
//
// Offsets (1.21.111 arm64, from the reference IDA work; other ABIs compile to
// no-ops): see the namespaces below. The packet handler vtable hooks are
// installed by the prepare script, like NormalTick.
#include <atomic>
#include <deque>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cfloat>

// --------------------------------------------------------------- variables --
bool chatModule = false, chatGreenText = false, chatFancy = false, chatClientSuffix = true, chatFakeName = false;
bool chatPrefixTag = false, chatPrefixUpper = true, chatPrefixLower = true, chatPrefixNums = false;
bool chatSuffixTag = true, chatSuffixUpper = true, chatSuffixLower = true, chatSuffixNums = true;
int chatPrefixLength = 8, chatSuffixLength = 8;
std::string chatClientName = "Astral";
std::string chatFakeNameValue;
bool chatCustomBefore = false, chatCustomAfter = false, chatCustomRandom = false;
std::vector<std::string> chatBeforePhrases = {"★"};
std::vector<std::string> chatAfterPhrases = {"⚔"};
static std::mutex g_textMutex;

bool popCounter = false, popCountSelf = false, popCountFriends = false;
bool popSendPop = false, popSendDeath = false, popRandomMessage = true;
std::vector<std::string> popMessages = {"@!player! just popped !pops! !totem!"};
std::vector<std::string> popDeathMessages = {"@!player! just died after popping !pops! !totem!"};

namespace astral_chat {
// ------------------------------------------------------------ send bridge ---
#if defined(__aarch64__)
namespace GatyoSend {
	enum : uintptr_t {
		ScreenModelExecuteCommand = 0x7029FC8,  // MinecraftScreenModel::executeCommand(std::string const&)
		TextPacketCreateChat = 0xA4A6DB8,       // TextPacket::createChat(autor, mensaje, filtrado, xuid, platformId)
		TextPacketDestroy = 0xA4A6B08,          // TextPacket::~TextPacket
	};
	static const int kClientPlatformId = 1208;  // std::string por valor
	static const int kClientUser = 1488;        // shared_ptr const&: el usuario con su xuid
	static const int kClientPacketSender = 2400;
	static const int kUserIsGuest = 40;         // vtable del usuario
	static const int kUserXuid = 184;           // vtable del usuario
	static const int kSenderSend = 24;          // vtable de PacketSender: send(Packet&)
	static const int kModelClient = 80;         // MinecraftScreenModel -> IClientInstance*
}

// sizeof(TextPacket) es 0xD0; mas de 16 bytes se devuelve por x8, como el juego.
struct GatyoTextPacket {
	alignas(16) std::uint8_t data[0x100];
};

template <typename T>
static T SendFn(uintptr_t offset) {
	return (T)getAbsoluteAddress(MineLib, offset);
}

static void RunCommandNow(const std::string& command) {
	if (!CI) return;
	alignas(16) void* model[16] = {};
	model[GatyoSend::kModelClient / sizeof(void*)] = CI;
	SendFn<void (*)(void*, const std::string&)>(GatyoSend::ScreenModelExecuteCommand)(model, command);
}

static void SendChatNow(const std::string& message) {
	if (!CI || !localPlayer) return;
	void* client = CI;
	void** vtable = *(void***)client;

	std::string xuid;
	void** user = ((void** (*)(void*))vtable[GatyoSend::kClientUser / 8])(client);
	if (user && user[0]) {
		void** userVtable = *(void***)user[0];
		if (!(((std::uint64_t (*)(void*))userVtable[GatyoSend::kUserIsGuest / 8])(user[0]) & 1)) {
			const std::string* id = ((const std::string* (*)(void*, int))userVtable[GatyoSend::kUserXuid / 8])(user[0], 1);
			if (id) xuid = *id;
		}
	}
	std::string platformId = ((std::string (*)(void*))vtable[GatyoSend::kClientPlatformId / 8])(client);
	std::string author = localPlayer->getName();
	std::optional<std::string> filtered;

	typedef GatyoTextPacket (*CreateChat)(const std::string&, const std::string&, const std::optional<std::string>&,
	                                      const std::string&, const std::string&);
	GatyoTextPacket packet = SendFn<CreateChat>(GatyoSend::TextPacketCreateChat)(author, message, filtered, xuid, platformId);
	void* sender = ((void* (*)(void*))vtable[GatyoSend::kClientPacketSender / 8])(client);
	if (sender) ((void (*)(void*, void*))(*(void***)sender)[GatyoSend::kSenderSend / 8])(sender, &packet);
	SendFn<void (*)(void*)>(GatyoSend::TextPacketDestroy)(&packet);
}
#else
static void RunCommandNow(const std::string&) {}
static void SendChatNow(const std::string&) {}
#endif

static std::mutex g_sendMutex;
static std::deque<std::string> g_sendQueue;
static const size_t kSendQueueMax = 16;

// Desde cualquier hilo. "/..." es un comando; lo demas, un mensaje.
inline void QueueSend(std::string text) {
	while (!text.empty() && (text.back() == ' ' || text.back() == '\n')) text.pop_back();
	if (text.empty() || text == "/") return;
	std::lock_guard<std::mutex> lock(g_sendMutex);
	if (g_sendQueue.size() < kSendQueueMax) g_sendQueue.push_back(text);
}

inline void ClearSendQueue() {
	std::lock_guard<std::mutex> lock(g_sendMutex);
	g_sendQueue.clear();
}

// Desde NormalTick: uno por tick, para no mandar varios mensajes juntos.
inline void FlushSendQueue() {
	std::string text;
	{
		std::lock_guard<std::mutex> lock(g_sendMutex);
		if (g_sendQueue.empty()) return;
		text = g_sendQueue.front();
		g_sendQueue.pop_front();
	}
	if (text.empty()) return;
	if (text[0] == '/') RunCommandNow(text);
	else SendChatNow(text);
}

// ------------------------------------------------------------ text hook -----
static std::atomic<unsigned long long> g_outgoingCount{0};

#if defined(__aarch64__)
namespace GatyoChat {
	enum : uintptr_t {
		TextPacketWrite = 0xA4A7A20,  // TextPacket::write(BinaryStream&) const, slot 7 del vtable
	};
	static const int kType = 44;
	static const int kAuthor = 48;
	static const int kMessage = 72;
	static const std::uint8_t kTypeChat = 1;
}

static std::string ChatRandomTag(int length, bool upper, bool lower, bool numbers) {
	std::string chars;
	if (upper) chars += "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
	if (lower) chars += "abcdefghijklmnopqrstuvwxyz";
	if (numbers) chars += "0123456789";
	if (chars.empty() || length <= 0) return "";
	static std::mt19937 rng{std::random_device{}()};
	std::uniform_int_distribution<size_t> pick(0, chars.size() - 1);
	std::string out;
	for (int i = 0; i < std::min(length, 32); i++) out += chars[pick(rng)];
	return out;
}

// Versalitas del original: letras (mayusculas y minusculas) y digitos a subindice.
static std::string ChatFancyImpl(const std::string& text) {
	static const char* const kLetters[26] = {
		"ᴀ", "ʙ", "ᴄ", "ᴅ", "ᴇ", "ꜰ", "ɢ", "ʜ", "ɪ", "ᴊ", "ᴋ", "ʟ", "ᴍ",
		"ɴ", "ᴏ", "ᴘ", "ǫ", "ʀ", "ꜱ", "ᴛ", "ᴜ", "ᴠ", "ᴡ", "x", "ʏ", "ᴢ",
	};
	static const char* const kDigits[10] = {"₀", "₁", "₂", "₃", "₄", "₅", "₆", "₇", "₈", "₉"};
	std::string out;
	for (char c : text) {
		if (c >= 'A' && c <= 'Z') out += kLetters[c - 'A'];
		else if (c >= 'a' && c <= 'z') out += kLetters[c - 'a'];
		else if (c >= '0' && c <= '9') out += kDigits[c - '0'];
		else out += c;
	}
	return out;
}

// Frase propia de una lista: en orden (una distinta por mensaje) o al azar.
// El llamador ya toma g_textMutex.
static std::string ChatPickPhrase(const std::vector<std::string>& list, size_t& next) {
	if (list.empty()) return "";
	size_t index;
	if (chatCustomRandom) {
		static std::mt19937 rng{std::random_device{}()};
		index = std::uniform_int_distribution<size_t>(0, list.size() - 1)(rng);
	} else {
		index = next++ % list.size();
	}
	return list[index];
}

static bool ChatIsSpace(char c) { return c == ' ' || c == '\t'; }

// `before` y `after` son las frases propias: van tal cual (sin versalitas) y
// con un espacio de separacion si la frase no lo trae.
static std::string ChatTransform(const std::string& message, const std::string& clientName,
                                 const std::string& before, const std::string& after) {
	std::string tagBefore = chatPrefixTag ? ChatRandomTag(chatPrefixLength, chatPrefixUpper, chatPrefixLower, chatPrefixNums) : "";
	std::string tagAfter = chatSuffixTag ? ChatRandomTag(chatSuffixLength, chatSuffixUpper, chatSuffixLower, chatSuffixNums) : "";
	std::string out;
	if (!tagBefore.empty()) out += tagBefore + " | ";
	out += message;
	if (chatClientSuffix && out.find(clientName) == std::string::npos) out += " | " + clientName;
	if (!tagAfter.empty()) out += " | " + tagAfter;
	if (chatFancy) out = ChatFancyImpl(out);
	if (!before.empty()) out = before + (ChatIsSpace(before.back()) ? "" : " ") + out;
	if (!after.empty()) out += (ChatIsSpace(after.front()) ? "" : " ") + after;
	if (chatGreenText) out = "> " + out;  // el "> " tiene que ir primero para que el texto salga verde
	return out;
}

void* (*old_TextPacketWrite)(void* packet, void* stream);
void* TextPacketWrite(void* packet, void* stream) {
	if (panic || !chatModule || *(std::uint8_t*)((char*)packet + GatyoChat::kType) != GatyoChat::kTypeChat) {
		return old_TextPacketWrite(packet, stream);
	}
	// el ultimo mensaje transformado: si el paquete se serializa de nuevo (o
	// vuelve como eco en un mundo local) no se transforma dos veces
	static std::string lastOut;
	std::string& message = *(std::string*)((char*)packet + GatyoChat::kMessage);
	if (!message.empty() && message[0] != '/' && message != lastOut) {
		std::string clientName, fakeName, before, after;
		{
			std::lock_guard<std::mutex> lock(g_textMutex);
			clientName = chatClientName.empty() ? "Astral" : chatClientName;
			fakeName = chatFakeNameValue;
			static size_t nextBefore = 0, nextAfter = 0;
			if (chatCustomBefore) before = ChatPickPhrase(chatBeforePhrases, nextBefore);
			if (chatCustomAfter) after = ChatPickPhrase(chatAfterPhrases, nextAfter);
		}
		message = ChatTransform(message, clientName, before, after);
		lastOut = message;
		g_outgoingCount.fetch_add(1, std::memory_order_relaxed);
		if (chatFakeName && !fakeName.empty()) *(std::string*)((char*)packet + GatyoChat::kAuthor) = fakeName;
	}
	return old_TextPacketWrite(packet, stream);
}

static void InstallTextHook() {
	A64HookFunction((void*)getAbsoluteAddress(MineLib, GatyoChat::TextPacketWrite), (void*)TextPacketWrite, (void**)&old_TextPacketWrite);
}
#else
static void InstallTextHook() {}
#endif

}  // namespace astral_chat

namespace astral_chat {
// Multiline editor for the phrase/message lists: one phrase per line, blank
// lines skipped. The buffer syncs into the target vector on every change;
// reset restores the defaults passed in by the caller.
struct PhraseListEditor {
	char buf[2048] = {0};
	bool init = false;
	void load(const std::vector<std::string>& list) {
		buf[0] = 0;
		size_t off = 0;
		for (const std::string& line : list) {
			int w = snprintf(buf + off, sizeof(buf) - off, "%s\n", line.c_str());
			if (w > 0 && off + (size_t)w < sizeof(buf)) off += (size_t)w; else break;
		}
		init = true;
	}
	void draw(const char* label, std::vector<std::string>& list, const char* resetLabel, const std::vector<std::string>& def) {
		if (!init) load(list);
		if (ImGui::InputTextMultiline(label, buf, sizeof(buf), ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * 4.5f))) {
			std::vector<std::string> out;
			std::string cur;
			for (char c : std::string(buf)) {
				if (c == '\n') {
					if (!cur.empty()) out.push_back(cur);
					cur.clear();
				} else if (c != '\r') cur.push_back(c);
			}
			if (!cur.empty()) out.push_back(cur);
			list = out;
		}
		if (ImGui::Button(resetLabel)) {
			list = def;
			load(list);
		}
		astral_desc("Restore the default phrase list.");
	}
};

// Settings panel for the chat suite.
static bool g_chatUiInit = false;
static char g_chatClientBuf[64] = {0};
static char g_chatFakeNameBuf[64] = {0};
static PhraseListEditor g_chatBeforeEditor, g_chatAfterEditor;
#include "setting_desc.h"
static void ui() {
	if (!g_chatUiInit) {
		snprintf(g_chatClientBuf, sizeof(g_chatClientBuf), "%s", chatClientName.c_str());
		snprintf(g_chatFakeNameBuf, sizeof(g_chatFakeNameBuf), "%s", chatFakeNameValue.c_str());
		g_chatUiInit = true;
	}
	bool on = chatModule;
	if (ImGui::Checkbox("Chat Module", &on)) chatModule = on;
	astral_desc("Rewrites outgoing chat (not commands).");
	ImGui::TextWrapped("Rewrites your outgoing chat messages (green > prefix, small caps, decoration tags, suffix and custom phrases). Commands starting with / are never rewritten.");
	ImGui::Checkbox("Green text (> )", &chatGreenText); ImGui::SameLine();
	ImGui::Checkbox("Fancy letters", &chatFancy);
	astral_desc("Green > prefix / small-caps fancy text.");
	ImGui::Checkbox("Client suffix", &chatClientSuffix); ImGui::SameLine();
	ImGui::Checkbox("Fake author name", &chatFakeName);
	astral_desc("Append client name / replace your name.");
	if (chatClientSuffix) { if (ImGui::InputText("Client name##chatclient", g_chatClientBuf, sizeof(g_chatClientBuf))) chatClientName = g_chatClientBuf; }
	if (chatClientSuffix) astral_desc("Client name to append.");
	if (chatFakeName) { if (ImGui::InputText("Author name##fake", g_chatFakeNameBuf, sizeof(g_chatFakeNameBuf))) chatFakeNameValue = g_chatFakeNameBuf; }
	if (chatFakeName) astral_desc("Fake author name to show.");
	ImGui::Separator();
	ImGui::Checkbox("Prefix tag", &chatPrefixTag);
	astral_desc("Insert a random tag before your message.");
	if (chatPrefixTag) {
		ImGui::SliderInt("Prefix length", &chatPrefixLength, 1, 32);
		astral_desc("Character count of the prefix tag.");
		ImGui::Checkbox("A-Z##prefixupper", &chatPrefixUpper); ImGui::SameLine();
		ImGui::Checkbox("a-z##prefixlower", &chatPrefixLower); ImGui::SameLine();
		ImGui::Checkbox("0-9##prefixnums", &chatPrefixNums);
		astral_desc("Character sets the tag is drawn from.");
	}
	ImGui::Checkbox("Suffix tag", &chatSuffixTag);
	astral_desc("Insert a random tag after your message.");
	if (chatSuffixTag) {
		ImGui::SliderInt("Suffix length", &chatSuffixLength, 1, 32);
		astral_desc("Character count of the suffix tag.");
		ImGui::Checkbox("A-Z##suffixupper", &chatSuffixUpper); ImGui::SameLine();
		ImGui::Checkbox("a-z##suffixlower", &chatSuffixLower); ImGui::SameLine();
		ImGui::Checkbox("0-9##suffixnums", &chatSuffixNums);
		astral_desc("Character sets the tag is drawn from.");
	}
	ImGui::Separator();
	ImGui::Checkbox("Custom before phrase", &chatCustomBefore); ImGui::SameLine();
	ImGui::Checkbox("Custom after phrase", &chatCustomAfter);
	astral_desc("Prepend / append your phrase list to messages.");
	if (chatCustomBefore || chatCustomAfter) ImGui::Checkbox("Random phrase (otherwise in order)", &chatCustomRandom);
	if (chatCustomBefore || chatCustomAfter) astral_desc("Pick phrases randomly instead of in order.");
	if (chatCustomBefore) g_chatBeforeEditor.draw("Before phrases##chatbefore", chatBeforePhrases, "Reset before phrases", {"★"});
	if (chatCustomBefore) astral_desc("Edit the phrases added before your message.");
	if (chatCustomAfter) g_chatAfterEditor.draw("After phrases##chatafter", chatAfterPhrases, "Reset after phrases", {"⚔"});
	if (chatCustomAfter) astral_desc("Edit the phrases added after your message.");
}
}
