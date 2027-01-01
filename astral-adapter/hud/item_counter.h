#pragma once
// Item counter HUD, ported from the archived Gatyo source. Counts the items
// crystal PvP clients usually care about - totems, golden apples (normal and
// enchanted), end crystals, ender pearls and experience bottles - in the
// 36-slot player inventory plus the offhand stack. Refreshed every 4th
// NormalTick, arm64 only; drawn as an icon row (or column) with counts on
// the HUD. Uses the game's own ItemStackBase::isInstance against the
// VanillaItemNames HashedStrings, like the original.
#include "item_counter_icons.h"

bool itemCounter = false, itemCounterVertical = false, itemCounterHideZero = true;

namespace astral_item_counter {
enum ItemKind { kTotem, kGapple, kEGapple, kCrystal, kPearl, kXpBottle, kKinds };
static const char* kKindLabels[kKinds] = {"Totems", "Golden apples", "Enchanted golden apples", "End crystals", "Ender pearls", "XP bottles"};
static const uintptr_t kNames[kKinds] = {
	0x10722418,  // VanillaItemNames::TotemOfUndying
	0x1071FCB8,  // VanillaItemNames::GoldenApple
	0x1071F678,  // VanillaItemNames::EnchantedGoldenApple
	0x1071F6A0,  // VanillaItemNames::EndCrystal
	0x1071F768,  // VanillaItemNames::EnderPearl
	0x1071F7B8,  // VanillaItemNames::ExperienceBottle
};
static const int kStackCount = 0x22;   // ItemStackBase: count (uint8)
static const int kPlayerInventory = 1392, kInventoryContainer = 184, kContainerGetItem = 8;
static const int kSlots = 36;
static int g_counts[kKinds] = {};
static int g_tick = 0;
static GLint g_textures[kKinds] = {};

// Forget texture names after Android destroys/recreates the overlay GL context.
static void astral_gl_reset_item_counter() {
	for (int i = 0; i < kKinds; i++) g_textures[i] = 0;
}

#if defined(__aarch64__)
static uintptr_t Base() {
	static uintptr_t base = 0;
	if (!base) base = getAbsoluteAddress(MineLib, 0);
	return base;
}

static bool IsNull(void* stack) {
	auto fn = (bool (*)(void*))(Base() + 0xd3e3d80);  // ItemStackBase::isNull
	return fn(stack);
}

static bool IsKind(void* stack, int kind) {
	auto fn = (bool (*)(void*, void*, bool))(Base() + 0xd3e11ac);  // ItemStackBase::isInstance
	return fn(stack, (void*)(Base() + kNames[kind]), false);
}

static void AddStack(void* stack, int* counts) {
	if (!stack || IsNull(stack)) return;
	for (int kind = 0; kind < kKinds; kind++) {
		if (IsKind(stack, kind)) {
			counts[kind] += *(uint8_t*)((char*)stack + kStackCount);
			return;
		}
	}
}
#endif

inline void tick(LocalPlayer* lp) {
#if !defined(__aarch64__)
	(void)lp;
#else
	if (!itemCounter || !lp) return;
	if (++g_tick < 4) return;
	g_tick = 0;
	int counts[kKinds] = {};
	uintptr_t base = Base();
	if (base) {
		void* playerInventory = *(void**)((char*)lp + kPlayerInventory);
		void* container = playerInventory ? *(void**)((char*)playerInventory + kInventoryContainer) : nullptr;
		if (container) {
			typedef void* (*GetItem)(void*, int);
			GetItem getItem = (*(GetItem**)container)[kContainerGetItem];
			for (int i = 0; i < kSlots; i++) AddStack(getItem(container, i), counts);
		}
		auto offhandSlot = (void* (*)(void*))(base + 0xc9486c8);  // Actor::getOffhandSlot
		AddStack(offhandSlot(lp), counts);
	}
	for (int i = 0; i < kKinds; i++) g_counts[i] = counts[i];
#endif
}

inline int countOf(int kind) {
	return kind >= 0 && kind < kKinds ? g_counts[kind] : 0;
}

// HUD row/column of icons with counts. Drawn bottom-left (fixed position);
// hidden kinds when itemCounterHideZero.
inline void draw() {
	if (!itemCounter) return;
	ImDrawList* draw_list = ImGui::GetBackgroundDrawList();
	float s = scaleGlobal;
	float icon = 34.0f * s;
	float gap = 8.0f * s;
	float pad = 8.0f * s;
	static const unsigned char* s_data[kKinds] = {ItemTotemIcon, ItemGappleIcon, ItemGappleIcon, ItemCrystalIcon, ItemPearlIcon, ItemXpBottleIcon};
	static const int s_sizes[kKinds] = {sizeof(ItemTotemIcon), sizeof(ItemGappleIcon), sizeof(ItemGappleIcon), sizeof(ItemCrystalIcon), sizeof(ItemPearlIcon), sizeof(ItemXpBottleIcon)};
	int shown[kKinds];
	int n = 0;
	for (int kind = 0; kind < kKinds; kind++) {
		int count = g_counts[kind];
		if (itemCounterHideZero && count <= 0) continue;
		if (!g_textures[kind]) g_textures[kind] = (GLint)CreateTextureFromMemoryPNG(const_cast<std::uint8_t*>(s_data[kind]), s_sizes[kind]);
		if (!g_textures[kind]) continue;
		shown[n++] = kind;
	}
	if (n == 0) return;
	float content = n * icon + (n - 1) * gap;
	ImVec2 contentSize = itemCounterVertical ? ImVec2(icon, content) : ImVec2(content, icon);
	float x = 12.0f * s;
	float y = (float)screenHeight - 24.0f * s - contentSize.y - pad * 2.0f;
	draw_list->AddRectFilled(ImVec2(x, y), ImVec2(x + contentSize.x + pad * 2.0f, y + contentSize.y + pad * 2.0f), IM_COL32(8, 6, 12, 150), 6.0f * s);
	for (int i = 0; i < n; i++) {
		int kind = shown[i];
		float off = i * (icon + gap);
		ImVec2 min(x + pad + (itemCounterVertical ? 0.0f : off), y + pad + (itemCounterVertical ? off : 0.0f));
		ImVec2 max(min.x + icon, min.y + icon);
		int count = g_counts[kind];
		draw_list->AddImage((ImTextureID)(uintptr_t)g_textures[kind], min, max);
		char text[16];
		snprintf(text, sizeof(text), "%d", count);
		ImVec2 textSize = ImGui::CalcTextSize(text);
		ImVec2 textPos(max.x - textSize.x + 2.0f * s, max.y - textSize.y + 2.0f * s);
		draw_list->AddText(ImVec2(textPos.x + 1.0f, textPos.y + 1.0f), IM_COL32(0, 0, 0, 200), text);
		draw_list->AddText(textPos, IM_COL32(245, 245, 250, 255), text);
	}
}

#include "setting_desc.h"
static void ui() {
	bool on = itemCounter;
	if (ImGui::Checkbox("Item Counter", &on)) itemCounter = on;
	astral_desc("Counts key items in inventory and offhand.");
	ImGui::TextWrapped("Shows how many of each key item you carry (totems, golden apples, end crystals, ender pearls, XP bottles) in the inventory and offhand.");
	ImGui::Checkbox("Vertical layout", &itemCounterVertical);
	astral_desc("Stack counters vertically instead of in a row.");
	ImGui::Checkbox("Hide zero counts", &itemCounterHideZero);
	astral_desc("Don't show items you have none of.");
}
}  // namespace astral_item_counter
