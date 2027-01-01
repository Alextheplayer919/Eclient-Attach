#pragma once
// Astral Panel, the Nibiru panel design ported onto this client's module
// registry: one big window with a vertical icon sidebar (page icons, chips,
// animated accent indicator and the Astral brand footer), a full-width search
// bar, a flow-gradient page header, the favorites strip and inline module
// rows with settings. The reopen bubble appears once the panel is closed;
// the backdrop dims the game and swallows touches while open.
#include <array>
#include <string>
#include <mutex>
#include <unordered_map>
#include <cmath>
#include <atomic>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
// stb_image is implemented in main.cpp (STB_IMAGE_IMPLEMENTATION there), so a
// second #include here would redefine everything; instead declare the two
// symbols this panel uses. STBIDEF is extern by default.
extern "C" {
unsigned char* stbi_load_from_memory(const unsigned char* buffer, int len, int* x, int* y, int* channels_in_file, int desired_channels);
void stbi_image_free(void* retval_from_stbi_load);
}
#include "astral_icons.h"
#include "setting_desc.h"

namespace astral_panel {
// Dense page ids. 6 is the Appearance page: no modules, only the Astral
// theme/color system (themes, accent presets, flow combinations).
enum { PAGE_MOVEMENT, PAGE_COMBAT, PAGE_BUILDING, PAGE_VISUALS, PAGE_OTHER, PAGE_HUD, PAGE_APPEARANCE, PAGE_COUNT };
// Panel pages map onto the module registry's category ids.
static const int kPageCategory[PAGE_COUNT] = {0, 1, 2, 4, 6, 7, -1};
static const char* const kPageNames[PAGE_COUNT] = {
	"Movement", "Combat", "Building", "Visuals", "Other", "HUD", "Appearance",
};
#if defined(__aarch64__)
static const char* const kAstralArch = "arm64";
#else
static const char* const kAstralArch = "arm32";
#endif

static bool g_open = true;
static bool g_wasOpen = true;
static bool g_dragged = false;
static bool g_bubbleInit = false;
static ImVec2 g_bubblePos = ImVec2(0, 0);
static std::unordered_map<std::string, bool> g_expanded;
static std::string g_search;
static std::mutex g_searchMutex;
static std::atomic<int> g_searchEditRequest{-1};
static const char* const kHintSearch = "/  Search for modules...";
static int g_page = PAGE_MOVEMENT;
static int g_lastPage = -1;
static double g_pageSwitchTime = -10.0;
static float g_indicatorRow = 0.0f;
static bool g_indicatorInit = false;
static double g_panelShownTime = -1.0;
// The panel can be collapsed to its title strip (the "minimize" affordance).
// While collapsed the overlay is treated as closed: no backdrop dim and the
// touch-passthrough rect covers only the strip, so the game is clickable.
static bool g_collapsed = false;
static int g_stripX = 0, g_stripY = 0, g_stripW = 0, g_stripH = 0;

static std::string trSearch() {
    std::lock_guard<std::mutex> lock(g_searchMutex);
    return g_search;
}

// Search bridge for the Android IME (mirrors the Keybinds quick-commands flow).
static int takeSearchEdit() { return g_searchEditRequest.exchange(-1); }
static std::string searchEditText() { return trSearch(); }
static void submitSearchEdit(const std::string& text) {
    std::lock_guard<std::mutex> lock(g_searchMutex);
    g_search = text;
    g_expanded.clear();
}
static bool searchActive() { return !trSearch().empty(); }

static bool matches(const std::string& query, const char* name) {
    if (query.empty()) return true;
    std::string q = query, n = name;
    for (auto& c : q) c = (char)std::tolower((unsigned char)c);
    for (auto& c : n) c = (char)std::tolower((unsigned char)c);
    return n.find(q) != std::string::npos;
}

// ---------------------------------------------------------------------------
// Sidebar page icons: cropped PNGs embedded via astral_icons.h, whitened at
// load so the draw-list tint can recolor them (accent when the page is
// selected, muted otherwise). Uploaded to GL once on first draw.
// ---------------------------------------------------------------------------
static GLuint g_pageIconTex[PAGE_COUNT] = {};
static ImVec2 g_pageIconSize[PAGE_COUNT];
static bool g_pageIconsReady = false;

static void AstralIconsEnsure() {
	if (g_pageIconsReady) return;
	g_pageIconsReady = true;
	static const unsigned char* const kBytes[PAGE_COUNT] = {
		astral_icons::movement_png, astral_icons::combat_png, astral_icons::building_png,
		astral_icons::visuals_png, astral_icons::other_png, astral_icons::hud_png,
		astral_icons::appearance_png,
	};
	static const unsigned int kSizes[PAGE_COUNT] = {
		astral_icons::movement_png_size, astral_icons::combat_png_size, astral_icons::building_png_size,
		astral_icons::visuals_png_size, astral_icons::other_png_size, astral_icons::hud_png_size,
		astral_icons::appearance_png_size,
	};
	for (int page = 0; page < PAGE_COUNT; page++) {
		int w = 0, h = 0, channels = 0;
		unsigned char* pixels = stbi_load_from_memory(kBytes[page], (int)kSizes[page], &w, &h, &channels, 4);
		if (!pixels) continue;
		for (size_t i = 0; i < (size_t)w * (size_t)h * 4; i += 4) {
			pixels[i] = 255;
			pixels[i + 1] = 255;
			pixels[i + 2] = 255;
		}
		GLuint tex = 0;
		glGenTextures(1, &tex);
		glBindTexture(GL_TEXTURE_2D, tex);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindTexture(GL_TEXTURE_2D, 0);
		stbi_image_free(pixels);
		g_pageIconTex[page] = tex;
		g_pageIconSize[page] = ImVec2((float)w, (float)h);
	}
}

// ---------------------------------------------------------------------------
// Favorites (persisted in the Astral config), star button, favorites strip.
// ---------------------------------------------------------------------------
static bool IsFavorite(const char* name) {
	return std::find(uiFavorites.begin(), uiFavorites.end(), name) != uiFavorites.end();
}

static void ToggleFavorite(const char* name) {
	auto it = std::find(uiFavorites.begin(), uiFavorites.end(), name);
	if (it != uiFavorites.end()) uiFavorites.erase(it);
	else uiFavorites.push_back(name);
}

static void DrawStar(ImDrawList* dl, ImVec2 center, float radius, ImU32 color, bool filled) {
	ImVec2 pts[10];
	for (int i = 0; i < 10; i++) {
		float r = (i % 2 == 0) ? radius : radius * 0.45f;
		float a = -IM_PI / 2.0f + i * IM_PI / 5.0f;
		pts[i] = ImVec2(center.x + cosf(a) * r, center.y + sinf(a) * r);
	}
	if (filled) {
		for (int i = 0; i < 10; i++) dl->AddTriangleFilled(center, pts[i], pts[(i + 1) % 10], color);
	} else {
		dl->AddPolyline(pts, 10, color, ImDrawFlags_Closed, ImMax(1.0f, 1.5f * scaleGlobal));
	}
}

static bool StarButton(const char* id, bool filled) {
	float size = ImGui::GetFrameHeight();
	bool pressed = ImGui::InvisibleButton(id, ImVec2(size, size));
	GatyoPalette p = GatyoGetPalette();
	ImVec2 min = ImGui::GetItemRectMin();
	ImU32 color = GatyoU32(filled ? p.secondary : (ImGui::IsItemHovered() ? p.accent : p.muted));
	DrawStar(ImGui::GetWindowDrawList(), ImVec2(min.x + size * 0.5f, min.y + size * 0.5f), size * 0.38f, color, filled);
	return pressed;
}

// A flat list of every module across pages, for search and favorites.
struct AstralModuleRef { int page; astral_module_menu::Module* module; };
static std::vector<AstralModuleRef> allModules() {
	std::vector<AstralModuleRef> out;
	for (int page = 0; page < PAGE_COUNT; page++) {
		if (page == PAGE_APPEARANCE) continue;
		int count = 0;
		astral_module_menu::Module* modules = astral_module_menu::list(kPageCategory[page], count);
		for (int i = 0; i < count; i++) out.push_back({page, modules + i});
	}
	return out;
}

static int pageEnabledCount(int page) {
	if (page == PAGE_APPEARANCE) return 0;
	int count = 0, enabled = 0;
	astral_module_menu::Module* modules = astral_module_menu::list(kPageCategory[page], count);
	for (int i = 0; i < count; i++) if (astral_module_menu::shortcutState(modules[i])) enabled++;
	return enabled;
}

static void DrawFavoritesStrip() {
	if (uiFavorites.empty()) return;
	static bool editing = false;
	GatyoPalette p = GatyoGetPalette();

	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, ImGui::GetFrameHeight() * 0.5f);
	float starSize = ImGui::GetFontSize();
	ImVec2 cursor = ImGui::GetCursorScreenPos();
	DrawStar(ImGui::GetWindowDrawList(), ImVec2(cursor.x + starSize * 0.5f, cursor.y + ImGui::GetFrameHeight() * 0.5f), starSize * 0.4f, GatyoU32(p.secondary), true);
	ImGui::Dummy(ImVec2(starSize, ImGui::GetFrameHeight()));
	ImGui::SameLine();
	ImGui::AlignTextToFramePadding();
	ImGui::PushStyleColor(ImGuiCol_Text, p.muted);
	ImGui::TextUnformatted("Favorites");
	ImGui::PopStyleColor();

	float right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
	int removeIndex = -1;
	std::vector<AstralModuleRef> modules = allModules();
	for (size_t i = 0; i < uiFavorites.size(); i++) {
		astral_module_menu::Module* found = nullptr;
		for (auto& ref : modules) if (uiFavorites[i] == ref.module->name) { found = ref.module; break; }
		if (!found) continue;
		char label[192];
		snprintf(label, sizeof(label), editing ? "%s  x###fav_%d" : "%s###fav_%d", found->name, (int)i);
		ImGui::SameLine();
		float width = ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f;
		if (ImGui::GetCursorScreenPos().x + width > right) ImGui::NewLine();

		bool on = astral_module_menu::shortcutState(*found);
		ImGui::PushStyleColor(ImGuiCol_Button, on ? GatyoAlpha(p.accent, 0.7f) : GatyoAlpha(p.off, 0.8f));
		ImGui::PushStyleColor(ImGuiCol_Text, on ? p.text : p.muted);
		if (ImGui::Button(label)) {
			if (editing) removeIndex = (int)i;
			else astral_module_menu::shortcutToggle(*found);
		}
		ImGui::PopStyleColor(2);
		if (on) ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), GatyoU32(GatyoAlpha(p.accent, 0.85f)), ImGui::GetStyle().FrameRounding, 0, ImMax(1.5f, scaleGlobal * 1.5f));
	}
	const char* editLabel = editing ? "Done" : "Edit";
	float editWidth = ImGui::CalcTextSize(editLabel, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f;
	ImGui::SameLine();
	if (ImGui::GetCursorScreenPos().x + editWidth > right) ImGui::NewLine();
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
	ImGui::PushStyleColor(ImGuiCol_Text, p.muted);
	if (ImGui::Button(editLabel)) editing = !editing;
	ImGui::PopStyleColor(2);
	ImGui::PopStyleVar();
	ImGui::Separator();
	if (removeIndex >= 0) uiFavorites.erase(uiFavorites.begin() + removeIndex);
}

// ---------------------------------------------------------------------------
// Search (the full-width field sits above the page content; results replace
// the page body).
// ---------------------------------------------------------------------------
static void DrawSearchField(float width) {
	GatyoPalette p = GatyoGetPalette();
	float height = ImGui::GetFrameHeight();
	ImVec2 pos = ImGui::GetCursorScreenPos();
	bool hasQuery = !trSearch().empty();
	float clearWidth = hasQuery ? height : 0.0f;

	if (ImGui::InvisibleButton("##astral_search", ImVec2(width - clearWidth, height))) {
		g_searchEditRequest.store(1);
	}
	bool hovered = ImGui::IsItemHovered();
	ImDrawList* dl = ImGui::GetWindowDrawList();
	ImVec2 max(pos.x + width, pos.y + height);
	dl->AddRectFilled(pos, max, GatyoU32(hovered ? p.hover : GatyoAlpha(p.panel, 0.85f)), height * 0.5f);
	dl->AddRect(pos, max, GatyoU32(GatyoAlpha(hasQuery ? p.accent : p.border, 0.9f)), height * 0.5f, 0, ImMax(1.0f, scaleGlobal * 1.5f));

	// magnifier
	float r = height * 0.2f;
	ImVec2 c(pos.x + height * 0.45f, pos.y + height * 0.45f);
	ImU32 iconColor = GatyoU32(p.muted);
	dl->AddCircle(c, r, iconColor, 12, ImMax(1.0f, 1.6f * scaleGlobal));
	dl->AddLine(ImVec2(c.x + r * 0.7f, c.y + r * 0.7f), ImVec2(c.x + r * 1.7f, c.y + r * 1.7f), iconColor, ImMax(1.0f, 1.8f * scaleGlobal));

	std::string query = trSearch();
	const char* text = hasQuery ? query.c_str() : kHintSearch + 3;
	ImVec2 textPos(pos.x + height * 0.9f, pos.y + ImGui::GetStyle().FramePadding.y);
	dl->PushClipRect(pos, ImVec2(max.x - clearWidth, max.y), true);
	dl->AddText(textPos, GatyoU32(hasQuery ? p.text : p.muted), text);
	dl->PopClipRect();

	if (hasQuery) {
		ImGui::SameLine(0, 0);
		if (ImGui::InvisibleButton("##astral_search_clear", ImVec2(clearWidth, height))) submitSearchEdit(std::string());
		ImVec2 cm = ImGui::GetItemRectMin();
		float k = height * 0.22f;
		ImVec2 cc(cm.x + height * 0.5f, cm.y + height * 0.5f);
		ImU32 xColor = GatyoU32(ImGui::IsItemHovered() ? p.accent : p.muted);
		dl->AddLine(ImVec2(cc.x - k, cc.y - k), ImVec2(cc.x + k, cc.y + k), xColor, ImMax(1.0f, 2.0f * scaleGlobal));
		dl->AddLine(ImVec2(cc.x + k, cc.y - k), ImVec2(cc.x - k, cc.y + k), xColor, ImMax(1.0f, 2.0f * scaleGlobal));
	}
}

static void DrawSearchResults() {
	GatyoPalette p = GatyoGetPalette();
	std::string query = trSearch();
	for (auto& c : query) c = (char)std::tolower((unsigned char)c);
	std::vector<AstralModuleRef> hits;
	for (auto& ref : allModules()) {
		if (matches(query, ref.module->name)) hits.push_back(ref);
	}

	ImGui::PushStyleColor(ImGuiCol_Text, p.muted);
	ImGui::Text("Results for \"%s\"", query.c_str());
	ImGui::PopStyleColor();
	ImGui::Separator();
	if (hits.empty()) {
		ImGui::TextDisabled("No matching modules");
		return;
	}
	for (auto& ref : hits) {
		astral_module_menu::Module& module = *ref.module;
		ImGui::PushID(module.name);
		bool favorite = IsFavorite(module.name);
		if (StarButton("##fav", favorite)) ToggleFavorite(module.name);
		ImGui::SameLine();
		bool enabled = astral_module_menu::shortcutState(module);
		ImGui::PushStyleColor(ImGuiCol_Button, enabled ? GatyoAlpha(p.accent, 0.75f) : GatyoAlpha(p.off, 0.8f));
		ImGui::PushStyleColor(ImGuiCol_Text, enabled ? p.text : p.muted);
		char label[192];
		snprintf(label, sizeof(label), "%s###toggle", module.name);
		if (ImGui::Button(label)) astral_module_menu::shortcutToggle(module);
		ImGui::PopStyleColor(2);

		const char* pageName = kPageNames[ref.page];
		char goLabel[128];
		snprintf(goLabel, sizeof(goLabel), "%s##go", pageName);
		float goWidth = ImGui::CalcTextSize(pageName).x + ImGui::GetStyle().FramePadding.x * 2.0f;
		ImGui::SameLine(ImMax(ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - goWidth));
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Text, p.muted);
		if (ImGui::Button(goLabel)) {
			g_page = ref.page;
			submitSearchEdit(std::string());
		}
		ImGui::PopStyleColor(2);

		if (module.desc) {
			ImGui::PushStyleColor(ImGuiCol_Text, p.muted);
			ImGui::TextWrapped("%s", module.desc);
			ImGui::PopStyleColor();
		}
		ImGui::Separator();
		ImGui::PopID();
	}
}

// ---------------------------------------------------------------------------
// Sidebar: page rows with PNG icons and enabled-count chips,
// animated accent bar, brand footer with the close button.
// ---------------------------------------------------------------------------
static void DrawSidebar(float width) {
	GatyoPalette p = GatyoGetPalette();
	ImGui::BeginChild("##astral_sidebar", ImVec2(width, 0), false, ImGuiWindowFlags_NoScrollbar);
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	ImDrawList* dl = ImGui::GetWindowDrawList();

	AstralIconsEnsure();
	const float kTopPad = 10.0f * scaleGlobal;
	ImGui::Dummy(ImVec2(0, kTopPad));

	const float itemHeight = 40.0f * scaleGlobal;
	const float spacing = 6.0f * scaleGlobal;
	ImVec2 selectedRow(0, 0);
	for (int page = 0; page < PAGE_COUNT; page++) {
		ImGui::PushID(page);
		bool selected = (page == g_page) && !searchActive();
		ImVec2 pos = ImGui::GetCursorScreenPos();
		float rowWidth = ImGui::GetContentRegionAvail().x;

		if (selected) selectedRow = ImVec2(pos.x, pos.y) ;
		bool hovered = false;
		ImGui::InvisibleButton("##page", ImVec2(rowWidth, itemHeight));
		hovered = ImGui::IsItemHovered();
		if (ImGui::IsItemClicked()) {
			g_page = page;
			submitSearchEdit(std::string());
		}
		if (selected) {
			int start = dl->VtxBuffer.Size;
			dl->AddRectFilled(pos, ImVec2(pos.x + rowWidth, pos.y + itemHeight), GatyoU32(ImVec4(1, 1, 1, 1)), itemHeight * 0.34f);
			GatyoShadeVerts(dl, start, dl->VtxBuffer.Size, false);
		} else if (hovered) {
			dl->AddRectFilled(pos, ImVec2(pos.x + rowWidth, pos.y + itemHeight), GatyoU32(GatyoAlpha(p.hover, 0.30f)), itemHeight * 0.34f);
		}

		const float iconX = pos.x + 12.0f * scaleGlobal + itemHeight * 0.44f;
		float target = itemHeight * 0.56f;
		ImVec2 texSize = g_pageIconSize[page];
		float k = target / ImMax(texSize.x, texSize.y);
		ImVec2 iconSize(texSize.x * k, texSize.y * k);
		ImVec2 center(iconX, pos.y + itemHeight * 0.5f);
		dl->AddImage((ImTextureID)(uintptr_t)g_pageIconTex[page],
		             ImVec2(center.x - iconSize.x * 0.5f, center.y - iconSize.y * 0.5f),
		             ImVec2(center.x + iconSize.x * 0.5f, center.y + iconSize.y * 0.5f),
		             ImVec2(0, 0), ImVec2(1, 1),
		             GatyoU32(selected ? p.accent : GatyoAlpha(p.text, 0.75f)));
		const float textX = pos.x + 12.0f * scaleGlobal + itemHeight * 0.74f;
		dl->AddText(ImVec2(textX, pos.y + (itemHeight - ImGui::GetFontSize()) * 0.5f), GatyoU32(selected ? p.text : p.muted), kPageNames[page]);

		int onCount = pageEnabledCount(page);
		if (onCount > 0) {
			char chip[16];
			snprintf(chip, sizeof(chip), "%d", onCount);
			ImVec2 ts = ImGui::CalcTextSize(chip);
			float pad = 7.0f * scaleGlobal;
			float chipH = ImGui::GetFontSize() + 4.0f * scaleGlobal;
			float chipW = ts.x + pad * 2.0f;
			ImVec2 cmin(pos.x + rowWidth - chipW - 8.0f * scaleGlobal, pos.y + (itemHeight - chipH) * 0.5f);
			ImVec2 cmax(cmin.x + chipW, cmin.y + chipH);
			dl->AddRectFilled(cmin, cmax, GatyoU32(GatyoAlpha(p.accent, selected ? 0.55f : 0.28f)), chipH * 0.5f);
			dl->AddText(ImVec2(cmin.x + pad, cmin.y + chipH * 0.5f - ts.y * 0.5f), GatyoU32(p.text), chip);
		}
		ImGui::PopID();
		ImGui::Dummy(ImVec2(0, spacing));
	}

	// animated accent bar next to the selected row (lerps, snaps when animations are off)
	float targetRow = selectedRow.y > 0.0f ? (selectedRow.y - ImGui::GetWindowPos().y - ImGui::GetStyle().WindowPadding.y - kTopPad) / (itemHeight + spacing) : (float)g_page;
	if (!g_indicatorInit) {
		g_indicatorRow = targetRow;
		g_indicatorInit = true;
	} else if (!uiAnimations) {
		g_indicatorRow = targetRow;
	} else {
		g_indicatorRow += (targetRow - g_indicatorRow) * ImMin(1.0f, ImGui::GetIO().DeltaTime * 16.0f * uiAnimSpeed);
	}
	if (selectedRow.y > 0.0f) {
		const float top = ImGui::GetWindowPos().y + ImGui::GetStyle().WindowPadding.y + kTopPad;
		float y = top + g_indicatorRow * (itemHeight + spacing);
		dl->AddRectFilled(ImVec2(ImGui::GetWindowPos().x, y), ImVec2(ImGui::GetWindowPos().x + 4.0f * scaleGlobal, y + itemHeight), GatyoU32(p.accent));
	}

	// brand footer pinned to the bottom (replaces the reference footer) + close button
	float footY = ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - ImGui::GetTextLineHeightWithSpacing() - 10.0f * scaleGlobal;
	if (ImGui::GetCursorScreenPos().y < footY) {
		ImVec2 foot(ImGui::GetWindowPos().x + 14.0f * scaleGlobal, footY);
		ImGui::SetCursorScreenPos(foot);
		int vstart = dl->VtxBuffer.Size;
		ImGui::TextUnformatted("astral");
		GatyoShadeVerts(dl, vstart, dl->VtxBuffer.Size, false);
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Text, GatyoAlpha(p.muted, 0.6f));
		ImGui::TextUnformatted(kAstralArch);
		ImGui::SameLine();
		ImGui::TextUnformatted("1.21.111");
		ImGui::PopStyleColor();
		// close button, right side of the footer
		float closeSize = ImGui::GetFrameHeight();
		ImGui::SetCursorScreenPos(ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - closeSize - 10.0f * scaleGlobal, footY - (closeSize - ImGui::GetTextLineHeight()) * 0.5f));
		if (ImGui::InvisibleButton("##astral_close", ImVec2(closeSize, closeSize))) { g_open = false; g_dragged = false; }
		bool closeHover = ImGui::IsItemHovered();
		ImVec2 cc(ImGui::GetItemRectMin().x + closeSize * 0.5f, ImGui::GetItemRectMin().y + closeSize * 0.5f);
		float k = closeSize * 0.22f;
		ImU32 xCol = GatyoU32(closeHover ? p.accent : p.muted);
		dl->AddLine(ImVec2(cc.x - k, cc.y - k), ImVec2(cc.x + k, cc.y + k), xCol, ImMax(1.0f, 2.0f * scaleGlobal));
		dl->AddLine(ImVec2(cc.x + k, cc.y - k), ImVec2(cc.x - k, cc.y + k), xCol, ImMax(1.0f, 2.0f * scaleGlobal));
	}
	ImGui::EndChild();
}

// ---------------------------------------------------------------------------
// Page header: gradient page title + thin brand underline (from the panel design).
// ---------------------------------------------------------------------------
static void DrawPageHeader(int page) {
	GatyoPalette p = GatyoGetPalette();
	ImDrawList* dl = ImGui::GetWindowDrawList();
	float titleSize = ImGui::GetFontSize() * 1.35f;
	ImVec2 pos = ImGui::GetCursorScreenPos();
	GatyoFlowText(dl, pos, kPageNames[page], titleSize, 1.0f, false);
	float lw = ImGui::CalcTextSize(kPageNames[page], nullptr, true).x * (titleSize / ImGui::GetFontSize());
	int vstart = dl->VtxBuffer.Size;
	dl->AddRectFilled(ImVec2(pos.x, pos.y + titleSize + 3.0f * scaleGlobal),
	                  ImVec2(pos.x + ImMin(lw, 150.0f * scaleGlobal), pos.y + titleSize + 5.5f * scaleGlobal),
	                  GatyoU32(ImVec4(1, 1, 1, 1)), 1.2f * scaleGlobal);
	GatyoShadeVerts(dl, vstart, dl->VtxBuffer.Size, false);

	// right: version, muted
	float right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
	const char* version = "Astral 1.21.111";
	ImVec2 ts = ImGui::CalcTextSize(version);
	ImGui::SetCursorScreenPos(ImVec2(right - ts.x, pos.y + (titleSize - ts.y) * 0.5f));
	ImGui::PushStyleColor(ImGuiCol_Text, GatyoAlpha(p.muted, 0.65f));
	ImGui::TextUnformatted(version);
	ImGui::PopStyleColor();
	ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + titleSize + 8.0f * scaleGlobal));
	ImGui::Dummy(ImVec2(0, 0));
}

// ---------------------------------------------------------------------------
// Module rows for a page: accent-dot toggle, star, name, inline settings.
// ---------------------------------------------------------------------------
static void DrawModuleRows(int page, const std::string& query) {
	int count = 0;
	astral_module_menu::Module* modules = astral_module_menu::list(kPageCategory[page], count);
	float rowH = 54.0f * scaleGlobal;
	int shown = 0;
	for (int i = 0; i < count; i++) {
		astral_module_menu::Module& module = modules[i];
		if (!matches(query, module.name)) continue;
		shown++;
		bool enabled = astral_module_menu::shortcutState(module);
		char key[64];
		snprintf(key, sizeof(key), "%d:%d", page, i);
		bool expanded = g_expanded[key];
		GatyoPalette p = GatyoGetPalette();
		float width = ImGui::GetContentRegionAvail().x;

		// animated pill toggle state (Nibiru-style two-line rows)
		static std::unordered_map<std::string, float> g_pillAnim;
		float& anim = g_pillAnim[std::string(key)];
		float target = enabled ? 1.0f : 0.0f;
		if (uiAnimations) anim += (target - anim) * ImMin(1.0f, ImGui::GetIO().DeltaTime * 14.0f * uiAnimSpeed);
		else anim = target;

		ImGui::PushID(key);
		ImVec2 rowStart = ImGui::GetCursorScreenPos();
		ImVec2 rowEnd(rowStart.x + width, rowStart.y + rowH);
		ImDrawList* rowDl = ImGui::GetWindowDrawList();
		float pillW = 46.0f * scaleGlobal, pillH = 23.0f * scaleGlobal;
		float pillX = rowStart.x + width - 82.0f * scaleGlobal - 8.0f * scaleGlobal - pillW;

		// toggle area: everything except pill, star and chevron
		ImGui::SetCursorScreenPos(rowStart);
		ImGui::InvisibleButton("##row", ImVec2(pillX - rowStart.x, rowH));
		bool hovered = ImGui::IsItemHovered();
		if (anim > 0.01f) rowDl->AddRectFilled(rowStart, rowEnd, GatyoU32(GatyoAlpha(p.accent, 0.16f * anim)), GatyoHudRounding() * 0.5f);
		if (hovered) rowDl->AddRectFilled(rowStart, rowEnd, GatyoU32(GatyoAlpha(p.hover, 0.22f)), GatyoHudRounding() * 0.5f);
		if (anim > 0.01f) rowDl->AddRectFilled(rowStart, ImVec2(rowStart.x + 3.0f * scaleGlobal * anim, rowEnd.y), GatyoU32(p.accent));
		if (hovered && astralUiTooltips && module.desc) ImGui::SetTooltip("%s", module.desc);
		if (ImGui::IsItemClicked()) {
			astral_module_menu::shortcutToggle(module);
			enabled = astral_module_menu::shortcutState(module);
			// Toggling a module opens its settings right away; toggling it off
			// collapses them again. The chevron still works for manual control.
			expanded = enabled;
			g_expanded[key] = enabled;
		}

		// two-line row: name on top, live summary under it
		float nameSize = ImGui::GetFontSize() * 0.94f;
		float sumSize = nameSize * 0.70f;
		float textX = rowStart.x + 14.0f * scaleGlobal;
		const char* summary = module.desc ? module.desc : (enabled ? "Enabled" : "Disabled");
		rowDl->PushClipRect(rowStart, ImVec2(pillX - 6.0f * scaleGlobal, rowEnd.y), true);
		rowDl->AddText(nullptr, nameSize, ImVec2(textX, rowStart.y + rowH * 0.13f),
		               enabled ? GatyoU32(p.text) : GatyoU32(p.muted), module.name);
		rowDl->AddText(nullptr, sumSize, ImVec2(textX, rowStart.y + rowH * 0.13f + nameSize * 1.04f),
		               GatyoU32(GatyoAlpha(p.muted, 0.75f)), summary);
		rowDl->PopClipRect();

		// pill toggle (tap target is the row itself; the pill is part of the toggle zone)
		{
			ImVec2 pillMin(pillX, rowStart.y + (rowH - pillH) * 0.5f);
			ImVec2 pillMax(pillMin.x + pillW, pillMin.y + pillH);
			float rounding = pillH * 0.5f;
			ImVec4 pillBg = GatyoMix(GatyoAlpha(p.off, 0.95f), GatyoAlpha(p.accent, 0.9f), anim);
			rowDl->AddRectFilled(pillMin, pillMax, GatyoU32(pillBg), rounding);
			float inset = ImMax(2.0f, pillH * 0.16f);
			float knob = pillH - inset * 2.0f;
			float knobX = pillMin.x + inset + (pillW - inset * 2.0f - knob) * anim;
			rowDl->AddRectFilled(ImVec2(knobX, pillMin.y + inset), ImVec2(knobX + knob, pillMin.y + inset + knob), GatyoU32(p.text), knob * 0.5f);
		}

		// star (favourite)
		ImGui::SetCursorScreenPos(ImVec2(rowStart.x + width - 82.0f * scaleGlobal, rowStart.y + (rowH - ImGui::GetFrameHeight()) * 0.5f));
		if (StarButton("##fav", IsFavorite(module.name))) ToggleFavorite(module.name);

		// expand chevron -> inline settings
		ImGui::SetCursorScreenPos(ImVec2(rowStart.x + width - 44.0f * scaleGlobal, rowStart.y + (rowH - ImGui::GetFrameHeight()) * 0.5f));
		if (ImGui::ArrowButton("##expand", expanded ? ImGuiDir_Down : ImGuiDir_Right)) g_expanded[key] = !expanded;

		ImGui::PopID();

		if (expanded) {
			// Nibiru-style accordion: indented group with an accent guide line,
			// roomier control rhythm, no boxed card.
			ImGui::Dummy(ImVec2(0, 2.0f * scaleGlobal));
			float indent = 12.0f * scaleGlobal;
			ImVec2 guideTop = ImGui::GetCursorScreenPos();
			ImGui::Indent(indent);
			ImGui::PushItemWidth(width - indent * 2.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f * scaleGlobal, 8.0f * scaleGlobal));
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(11.0f * scaleGlobal, 7.0f * scaleGlobal));
			ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 14.0f * scaleGlobal);
			astral_module_menu::settingsPanel(module, GatyoAlpha(p.accent, 1.0f));
			ImGui::PopStyleVar(3);
			ImGui::PopItemWidth();
			ImGui::Unindent(indent);
			float guideBottom = ImGui::GetCursorScreenPos().y - 2.0f * scaleGlobal;
			rowDl->AddLine(ImVec2(guideTop.x + indent * 0.35f, guideTop.y + 2.0f * scaleGlobal),
			               ImVec2(guideTop.x + indent * 0.35f, guideBottom),
			               GatyoU32(GatyoAlpha(p.accent, 0.6f)), ImMax(1.0f, 1.5f * scaleGlobal));
			ImGui::Dummy(ImVec2(0, 4.0f * scaleGlobal));
		}
		ImGui::Dummy(ImVec2(0, 2.0f * scaleGlobal));
	}
	if (shown == 0) ImGui::TextDisabled("No matching modules");
}

// ---------------------------------------------------------------------------
// Appearance page: the Astral color system.
// Themes x accent presets x visual color modes, with a live preview bar.
// Every control applies instantly and persists to astral-config.json.
// ---------------------------------------------------------------------------
static void AstralSectionTitle(const char* text) {
	GatyoPalette p = GatyoGetPalette();
	ImGui::PushStyleColor(ImGuiCol_Text, p.muted);
	ImGui::TextUnformatted(text);
	ImGui::PopStyleColor();
}

static void DrawAccentSwatches() {
	GatyoPalette p = GatyoGetPalette();
	for (int i = 0; i < IM_ARRAYSIZE(kAccentPresets); i++) {
		const GatyoAccentPreset& preset = kAccentPresets[i];
		ImVec4 col = GatyoRgb(preset.r, preset.g, preset.b);
		float size = ImGui::GetFrameHeight() * 1.15f;
		bool selected = uiAccent[0] == col.x && uiAccent[1] == col.y && uiAccent[2] == col.z;
		ImGui::PushID(i);
		ImGui::PushStyleColor(ImGuiCol_Button, col);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, GatyoAlpha(col, 0.85f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, col);
		if (ImGui::Button("##swatch", ImVec2(size, size))) {
			uiAccent[0] = col.x; uiAccent[1] = col.y; uiAccent[2] = col.z;
			astralConfigSave();
		}
		ImGui::PopStyleColor(3);
		if (selected) {
			ImDrawList* dl = ImGui::GetWindowDrawList();
			ImVec2 min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax();
			dl->AddRect(ImVec2(min.x - 2.0f, min.y - 2.0f), ImVec2(max.x + 2.0f, max.y + 2.0f), GatyoU32(p.text), 4.0f, 0, ImMax(1.5f, scaleGlobal * 1.5f));
		}
		if (i + 1 < IM_ARRAYSIZE(kAccentPresets)) ImGui::SameLine();
		ImGui::PopID();
	}
	ImGui::SameLine();
}

// Live gradient preview: shows the current way colors combine (accent / flow / rainbow).
static void DrawColorPreview() {
	GatyoPalette p = GatyoGetPalette();
	ImGui::PushStyleColor(ImGuiCol_Text, p.muted);
	ImGui::TextUnformatted("Preview");
	ImGui::PopStyleColor();
	ImDrawList* dl = ImGui::GetWindowDrawList();
	ImVec2 pos = ImGui::GetCursorScreenPos();
	float width = ImGui::GetContentRegionAvail().x;
	float height = ImGui::GetFrameHeight() * 1.5f;
	const int segments = 48;
	for (int i = 0; i < segments; i++) {
		float x0 = pos.x + width * (float)i / segments;
		float x1 = pos.x + width * (float)(i + 1) / segments;
		ImVec4 c = GatyoVisualColor(ImVec2((x0 + x1) * 0.5f, pos.y), 1.0f);
		dl->AddRectFilled(ImVec2(x0, pos.y), ImVec2(x1 + 1.0f, pos.y + height), GatyoU32(c));
	}
	dl->AddRect(pos, ImVec2(pos.x + width, pos.y + height), GatyoU32(GatyoAlpha(p.border, 0.9f)), GatyoHudRounding() * 0.5f);
	ImGui::Dummy(ImVec2(0, height + 4.0f * scaleGlobal));
}

static void DrawAppearancePage() {
	GatyoPalette p = GatyoGetPalette();

	AstralSectionTitle("ClickGUI layout");
	{
		const float btnW = ImGui::GetFontSize() * 7.2f;
		ImGui::PushStyleColor(ImGuiCol_Button, uiClassicLayout ? GatyoAlpha(p.off, 0.9f) : p.accent);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, uiClassicLayout ? GatyoAlpha(p.off, 0.9f) : GatyoAlpha(p.accent, 0.85f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, p.accent);
		if (ImGui::Button("Astral panel", ImVec2(btnW, 0.0f)) && uiClassicLayout) {
			uiClassicLayout = false;
			astralConfigSave();
		}
		ImGui::PopStyleColor(3);
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, uiClassicLayout ? p.accent : GatyoAlpha(p.off, 0.9f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, uiClassicLayout ? GatyoAlpha(p.accent, 0.85f) : GatyoAlpha(p.off, 0.9f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, p.accent);
		if (ImGui::Button("Classic board", ImVec2(btnW, 0.0f)) && !uiClassicLayout) {
			uiClassicLayout = true;
			astralConfigSave();
		}
		ImGui::PopStyleColor(3);
	}
	astral_desc("Astral panel is the sidebar layout; Classic board shows all categories as floating dark-blue windows.");

	AstralSectionTitle("Theme");
	ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.75f);
	if (ImGui::BeginCombo("Theme##astral", kThemeNames[uiTheme])) {
		for (int i = 0; i < IM_ARRAYSIZE(kThemeNames); i++) {
			if (ImGui::Selectable(kThemeNames[i], uiTheme == i)) {
				uiTheme = i;
				astralConfigSave();
			}
		}
		ImGui::EndCombo();
	}
	ImGui::PopItemWidth();
	astral_desc("Base theme of the whole menu.");

	if (uiTheme == 3) {  // Manual palette, from the reference
		AstralSectionTitle("Manual palette");
		if (ImGui::ColorEdit3("Background", uiManualBg, ImGuiColorEditFlags_NoInputs)) astralConfigSave();
		astral_desc("Window backdrop color.");
		if (ImGui::ColorEdit3("Panel", uiManualPanel, ImGuiColorEditFlags_NoInputs)) astralConfigSave();
		astral_desc("Panel inner color.");
		if (ImGui::ColorEdit3("Border", uiManualBorder, ImGuiColorEditFlags_NoInputs)) astralConfigSave();
		astral_desc("Panel border color.");
		if (ImGui::ColorEdit3("Text", uiManualText, ImGuiColorEditFlags_NoInputs)) astralConfigSave();
		astral_desc("Main text color.");
		if (ImGui::ColorEdit3("Muted", uiManualMuted, ImGuiColorEditFlags_NoInputs)) astralConfigSave();
		astral_desc("Faded text color.");
		if (ImGui::ColorEdit3("Secondary", uiManualSecondary, ImGuiColorEditFlags_NoInputs)) astralConfigSave();
		astral_desc("Secondary text color.");
		if (ImGui::ColorEdit3("Off", uiManualOff, ImGuiColorEditFlags_NoInputs)) astralConfigSave();
		astral_desc("Disabled item color.");
	}

	AstralSectionTitle("Accent");
	DrawAccentSwatches();
	astral_desc("Tap a preset to recolor the accent.");
	if (ImGui::ColorEdit3("Custom accent", uiAccent, ImGuiColorEditFlags_NoInputs)) astralConfigSave();
	astral_desc("Your accent override.");

	AstralSectionTitle("Color combination");
	const char* modes[] = { "Accent (fixed)", "Flow (A -> B)", "Rainbow" };
	ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.75f);
	if (ImGui::BeginCombo("Mode##astral", modes[visualColorMode])) {
		for (int i = 0; i < 3; i++) {
			if (ImGui::Selectable(modes[i], visualColorMode == i)) {
				visualColorMode = i;
				astralConfigSave();
			}
		}
		ImGui::EndCombo();
	}
	ImGui::PopItemWidth();
	astral_desc("Accent, flowing A-to-B, or rainbow.");
	if (visualColorMode == 1) {
		if (ImGui::ColorEdit3("Flow A", flowColorA, ImGuiColorEditFlags_NoInputs)) astralConfigSave();
		astral_desc("Flow start color.");
		if (ImGui::ColorEdit3("Flow B", flowColorB, ImGuiColorEditFlags_NoInputs)) astralConfigSave();
		astral_desc("Flow end color.");
	}
	if (visualColorMode != 0) {
		if (ImGui::SliderFloat("Flow speed", &flowSpeed, 0.1f, 5.0f, "%.2fx")) astralConfigSave();
		astral_desc("How fast colors flow.");
	}
	DrawColorPreview();

	AstralSectionTitle("Panel");
	if (ImGui::SliderFloat("Background opacity", &uiGlassOpacity, 0.2f, 1.0f, "%.2f")) astralConfigSave();
	astral_desc("Menu glass opacity.");
	if (ImGui::SliderFloat("Corner rounding", &uiRounding, 0.0f, 32.0f, "%.0f px")) astralConfigSave();
	astral_desc("Panel corner radius.");
	if (ImGui::Checkbox("Panel shadow", &uiHudShadow)) astralConfigSave();
	astral_desc("Draw a shadow behind the panel.");

	AstralSectionTitle("Motion");
	if (ImGui::Checkbox("Animations", &uiAnimations)) astralConfigSave();
	astral_desc("Enable panel animations.");
	ImGui::BeginDisabled(!uiAnimations);
	if (ImGui::SliderFloat("Animation speed", &uiAnimSpeed, 0.25f, 3.0f, "%.2fx")) astralConfigSave();
	astral_desc("How fast panel animations play.");
	ImGui::EndDisabled();

	ImGui::Separator();
	if (ImGui::Button("Reset appearance")) {
		astralConfigReset();
	}
	ImGui::SameLine();
	if (ImGui::Button("Reset GUI scale")) astralGuiScale = 1.0f;
	ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x);
	if (ImGui::SliderFloat("GUI scale", &astralGuiScale, 0.70f, 1.40f, "%.2fx")) { /* applied by the frame loop */ }
	astral_desc("Menu size multiplier.");
	ImGui::PopItemWidth();
	ImGui::TextWrapped("Appearance is saved to xal/astral-config.json automatically.");
}

// ---------------------------------------------------------------------------
// TouchScroll, vendored from the panel design (touch scroll for children),
// moved above first use.
// ---------------------------------------------------------------------------
// Last visible frame timestamp for the config autosave.
static double g_lastConfigSave = 0.0;
static void tickConfigAutosave() {
    double now = ImGui::GetTime();
    if (now - g_lastConfigSave >= 5.0) {
        g_lastConfigSave = now;
        astralConfigSave();
    }
}

static bool g_touchScrolled = false;

static void BeginTouchFrame() {
	if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
		g_touchScrolled = false;
	}
}

static void TouchScroll(bool stealActive = false) {
	ImGuiContext& g = *GImGui;
	bool windowMove = g.ActiveIdWindow && g.ActiveId == g.ActiveIdWindow->MoveId;
	bool ownActive = stealActive && g.ActiveIdWindow == g.CurrentWindow;
	bool canScroll = !ImGui::IsAnyItemActive() || windowMove || ownActive;
	if (!canScroll || !ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem | ImGuiHoveredFlags_ChildWindows)) return;
	if (!ImGui::IsMouseDragging(ImGuiMouseButton_Left, 10.0f * scaleGlobal)) return;
	g_touchScrolled = true;
	if (ownActive && !windowMove) ImGui::ClearActiveID();
	ImVec2 drag = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left);
	if (fabsf(drag.y) <= fabsf(drag.x)) return;
	ImGui::SetScrollY(ImGui::GetScrollY() - ImGui::GetIO().MouseDelta.y);
}

// ---------------------------------------------------------------------------
// Classic Board: the alternative ClickGUI, selected under Appearance -> ClickGUI layout.
// Floating dark-blue windows, one per category (Appearance gets its own), all
// shown at once and freely draggable; the native title-bar arrow collapses
// each window to its header, and the "+" button next to a module expands its
// settings inline (the same accordion as the Astral panel). Deliberately
// square, dark blue, minimal — no rainbow flow, no sidebar, no pills.
// The Astral panel is untouched and stays the default.
// ---------------------------------------------------------------------------
static constexpr ImVec4 kClassicPanelBg(0.063f, 0.114f, 0.204f, 0.97f);     // dark navy panel body
static constexpr ImVec4 kClassicHeaderBg(0.086f, 0.157f, 0.278f, 1.0f);     // dark blue title bar
static constexpr ImVec4 kClassicHeaderActive(0.110f, 0.200f, 0.345f, 1.0f); // focused/hovered title bar
static constexpr ImVec4 kClassicBorder(0.180f, 0.310f, 0.510f, 1.0f);       // thin blue border
static constexpr ImVec4 kClassicText(0.878f, 0.918f, 1.0f, 1.0f);           // cold white text
static constexpr ImVec4 kClassicMuted(0.522f, 0.612f, 0.780f, 1.0f);        // faded steel-blue text
static constexpr ImVec4 kClassicAccent(0.357f, 0.612f, 0.973f, 1.0f);       // classic blue accent
static constexpr ImVec4 kClassicDeepBg(0.039f, 0.071f, 0.125f, 1.0f);       // scrollbar trough

static void ClassicPushFrameStyle() {
	ImGui::PushStyleColor(ImGuiCol_WindowBg, kClassicPanelBg);
	ImGui::PushStyleColor(ImGuiCol_TitleBg, kClassicHeaderBg);
	ImGui::PushStyleColor(ImGuiCol_TitleBgActive, kClassicHeaderActive);
	ImGui::PushStyleColor(ImGuiCol_TitleBgCollapsed, kClassicHeaderBg);
	ImGui::PushStyleColor(ImGuiCol_Border, kClassicBorder);
	ImGui::PushStyleColor(ImGuiCol_Text, kClassicText);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, kClassicDeepBg);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, kClassicBorder);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, kClassicHeaderActive);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, kClassicAccent);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, ImMax(1.0f, scaleGlobal));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f * scaleGlobal, 6.0f * scaleGlobal));
}
static void ClassicPopFrameStyle() {
	ImGui::PopStyleVar(3);
	ImGui::PopStyleColor(10);
}

// One module row: name (tap toggles) + "+" expander. Inline accordion reuses
// settingsPanel() and shares g_expanded with the Astral panel under a
// distinct key prefix, so both layouts keep their own expand state.
static void ClassicModuleRow(int page, int index, const astral_module_menu::Module& module) {
	const float width = ImGui::GetContentRegionAvail().x;
	const float rowH = 32.0f * scaleGlobal;
	const float plus = 20.0f * scaleGlobal;
	bool enabled = astral_module_menu::shortcutState(module);
	char key[48];
	snprintf(key, sizeof(key), "c%d:%d", page, index);
	auto it = g_expanded.find(key);
	bool expanded = it != g_expanded.end() ? it->second : false;

	ImGui::PushID(key);
	ImVec2 start = ImGui::GetCursorScreenPos();
	ImVec2 end(start.x + width, start.y + rowH);
	ImDrawList* dl = ImGui::GetWindowDrawList();
	if (enabled) dl->AddRectFilled(start, end, GatyoU32(GatyoAlpha(kClassicAccent, 0.16f)));

	const float plusX = end.x - plus - scaleGlobal;
	ImGui::SetCursorScreenPos(start);
	ImGui::InvisibleButton("##toggle", ImVec2(std::max(1.0f, plusX - start.x), rowH));
	bool hovered = ImGui::IsItemHovered();
	if (hovered) dl->AddRectFilled(start, ImVec2(plusX, end.y), GatyoU32(GatyoAlpha(kClassicAccent, 0.10f)));
	if (ImGui::IsItemClicked()) {
		astral_module_menu::shortcutToggle(module);
		enabled = astral_module_menu::shortcutState(module);
		expanded = enabled;   // toggling a module shows its settings right away, like the panel
		g_expanded[key] = enabled;
	}
	if (hovered && astralUiTooltips && module.desc) ImGui::SetTooltip("%s", module.desc);

	const float nameSize = ImGui::GetFontSize() * 0.92f;
	dl->PushClipRect(start, ImVec2(plusX, end.y), true);
	dl->AddText(nullptr, nameSize, ImVec2(start.x + 5.0f * scaleGlobal, start.y + (rowH - nameSize) * 0.5f),
	            GatyoU32(enabled ? kClassicText : kClassicMuted), module.name);
	dl->PopClipRect();
	// hairline separator, classic list look
	dl->AddLine(ImVec2(start.x, end.y), end, GatyoU32(GatyoAlpha(kClassicBorder, 0.55f)), ImMax(1.0f, scaleGlobal * 0.6f));

	ImGui::SetCursorScreenPos(ImVec2(plusX, start.y + (rowH - plus) * 0.5f));
	ImGui::PushStyleColor(ImGuiCol_Button, kClassicHeaderBg);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kClassicHeaderActive);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, GatyoAlpha(kClassicAccent, 0.9f));
	ImGui::PushStyleColor(ImGuiCol_Border, kClassicBorder);
	ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, ImMax(1.0f, scaleGlobal * 0.75f));
	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
	if (ImGui::Button(expanded ? "-##plus" : "+##plus", ImVec2(plus, plus))) {
		expanded = !expanded;
		g_expanded[key] = expanded;
	}
	ImGui::PopStyleVar(3);
	ImGui::PopStyleColor(4);
	ImGui::PopID();

	if (expanded) {
		ImGui::Dummy(ImVec2(0, 1.0f * scaleGlobal));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f * scaleGlobal, 5.0f * scaleGlobal));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(7.0f * scaleGlobal, 4.0f * scaleGlobal));
		astral_module_menu::settingsPanel(module, kClassicAccent);
		ImGui::PopStyleVar(2);
		ImGui::Dummy(ImVec2(0, 2.0f * scaleGlobal));
	}
}

static void DrawClassicWindow(int page, float panelW, float panelH, ImVec2 defaultPos) {
	char title[64];
	snprintf(title, sizeof(title), "%s###classic_%d", kPageNames[page], page);
	ImGui::SetNextWindowPos(defaultPos, ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(panelW, panelH), ImGuiCond_FirstUseEver);
	ClassicPushFrameStyle();
	ImGui::Begin(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoFocusOnAppearing /* collapse arrow stays */);
	ImGui::BeginChild("##classic_child", ImVec2(0, 0), false);
	if (page == PAGE_APPEARANCE) {
		DrawAppearancePage();
	} else {
		int count = 0;
		astral_module_menu::Module* modules = astral_module_menu::list(kPageCategory[page], count);
		for (int i = 0; i < count; i++) ClassicModuleRow(page, i, modules[i]);
	}
	TouchScroll();
	ImGui::EndChild();
	ImGui::End();
	ClassicPopFrameStyle();
}

// Search mode: all matching modules in one centered window, same rows.
static void DrawClassicSearchResults() {
	std::string query = trSearch();
	ImVec2 size(std::min(screenWidth * 0.88f, 620.0f * scaleGlobal * astralGuiScale),
	            std::min(screenHeight * 0.60f, 470.0f * scaleGlobal));
	ImGui::SetNextWindowPos(ImVec2(screenWidth * 0.5f, screenHeight * 0.14f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.0f));
	ImGui::SetNextWindowSize(size, ImGuiCond_FirstUseEver);
	ClassicPushFrameStyle();
	ImGui::Begin("Search results###classic_search_results", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoFocusOnAppearing);
	ImGui::BeginChild("##classic_search_child", ImVec2(0, 0), false);
	int shown = 0;
	for (auto& ref : allModules()) {
		if (!matches(query, ref.module->name)) continue;
		int count = 0;
		astral_module_menu::Module* modules = astral_module_menu::list(kPageCategory[ref.page], count);
		ClassicModuleRow(ref.page, modules ? (int)(ref.module - modules) : 0, *ref.module);
		shown++;
	}
	if (shown == 0) {
		ImGui::PushStyleColor(ImGuiCol_Text, kClassicMuted);
		ImGui::TextUnformatted("No matching modules");
		ImGui::PopStyleColor();
	}
	TouchScroll();
	ImGui::EndChild();
	ImGui::End();
	ClassicPopFrameStyle();
}

// Bottom bar: the search field (shared component) plus an explicit Close
// button, since the classic layout has no sidebar for one.
static void DrawClassicBottomBar() {
	const float barW = std::min(screenWidth * 0.72f, 560.0f * scaleGlobal * astralGuiScale);
	const float height = ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.y * 2.0f;
	ImGui::SetNextWindowPos(ImVec2(screenWidth * 0.5f, screenHeight - 12.0f * scaleGlobal), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
	ImGui::SetNextWindowSize(ImVec2(barW, height), ImGuiCond_Always);
	ImGui::SetNextWindowBgAlpha(0.0f);
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
	                          ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav;
	if (ImGui::Begin("##classic_bottom_bar", nullptr, flags)) {
		const float closeW = ImGui::GetFontSize() * 3.4f;
		const float gap = ImGui::GetStyle().ItemSpacing.x;
		ImGui::BeginChild("##classic_search_host", ImVec2(ImMax(1.0f, barW - closeW - gap), ImGui::GetFrameHeight()), false, ImGuiWindowFlags_NoScrollbar);
		DrawSearchField(ImGui::GetContentRegionAvail().x);
		ImGui::EndChild();
		ImGui::SameLine(0, gap);
		ImGui::PushStyleColor(ImGuiCol_Button, kClassicHeaderBg);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kClassicHeaderActive);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, GatyoAlpha(kClassicAccent, 0.9f));
		ImGui::PushStyleColor(ImGuiCol_Border, kClassicBorder);
		ImGui::PushStyleColor(ImGuiCol_Text, kClassicText);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, ImMax(1.0f, scaleGlobal * 0.75f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
		if (ImGui::Button("Close", ImVec2(closeW, ImGui::GetFrameHeight()))) g_open = false;
		ImGui::PopStyleVar(2);
		ImGui::PopStyleColor(5);
	}
	ImGui::End();
}

static void DrawClassicBoard() {
	const float gap = 8.0f * scaleGlobal;
	const float margin = 10.0f * scaleGlobal;
	const float panelW = std::clamp(150.0f * scaleGlobal * astralGuiScale, 172.0f, 232.0f);
	const float panelH = std::clamp(screenHeight * 0.55f, 150.0f, screenHeight * 0.80f);
	int cols = std::max(1, (int)((screenWidth - margin * 2.0f + gap) / (panelW + gap)));
	if (searchActive()) {
		DrawClassicSearchResults();
	} else {
		for (int page = 0, index = 0; page < PAGE_COUNT; page++, index++) {
			int col = index % cols, row = index / cols;
			ImVec2 defaultPos(margin + col * (panelW + gap), margin + row * (panelH + gap));
			DrawClassicWindow(page, panelW, panelH, defaultPos);
		}
	}
	DrawClassicBottomBar();
}

// Backdrop (dims the game and swallows touches) with optional custom image.
// ---------------------------------------------------------------------------
static GLuint g_bgImageTexture = 0;
static bool g_bgImageTried = false;
static void loadUiBgImage() {
	g_bgImageTried = true;
	if (g_bgImageTexture) { glDeleteTextures(1, &g_bgImageTexture); g_bgImageTexture = 0; }
	std::string data;
	for (const char* ext : {".png", ".jpg"}) {
		std::ifstream file(std::string("/data/data/") + GameName + "/xal/menu_bg" + ext, std::ios::binary);
		if (file) data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
		if (!data.empty()) break;
	}
	if (!data.empty()) g_bgImageTexture = CreateTextureFromMemoryPNG((const unsigned char*)data.data(), (int)data.size());
}

// Android destroys and recreates the overlay GL context on pause/resume
// without killing the process. Old texture names are meaningless in the new
// context; forget them so lazy-loading re-uploads. Do not glDeleteTextures
// here — the old context is already gone.
static void resetGlObjects() {
	for (int page = 0; page < PAGE_COUNT; page++) g_pageIconTex[page] = 0;
	g_pageIconsReady = false;
	g_bgImageTexture = 0;
	g_bgImageTried = false;
}

static void drawBubble() {
	float size = std::clamp(screenHeight * 0.13f, 84.0f, 150.0f);
	if (!g_bubbleInit) {
		g_bubblePos = ImVec2(screenWidth - size - 24.0f * scaleGlobal, screenHeight - size - 90.0f * scaleGlobal);
		g_bubbleInit = true;
	}
	g_bubblePos.x = std::clamp(g_bubblePos.x, 0.0f, screenWidth - size);
	g_bubblePos.y = std::clamp(g_bubblePos.y, 0.0f, screenHeight - size);
	ImGui::SetNextWindowPos(g_bubblePos, ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(size, size), ImGuiCond_Always);
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav;
	if (!ImGui::Begin("##astral_bubble", nullptr, flags)) { ImGui::End(); return; }
	ImDrawList* dl = ImGui::GetWindowDrawList();
	GatyoPalette p = GatyoGetPalette();
	ImGui::SetCursorScreenPos(g_bubblePos);
	ImGui::InvisibleButton("##astral_bubble-btn", ImVec2(size, size));
	bool hovered = ImGui::IsItemHovered();
	if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 12.0f * scaleGlobal)) {
		g_dragged = true;
		g_bubblePos.x += ImGui::GetIO().MouseDelta.x;
		g_bubblePos.y += ImGui::GetIO().MouseDelta.y;
	}
	if (ImGui::IsItemDeactivated() && !g_dragged) g_open = true;
	ImVec2 center(g_bubblePos.x + size * 0.5f, g_bubblePos.y + size * 0.5f);
	int start = dl->VtxBuffer.Size;
	dl->AddCircleFilled(center, size * 0.5f, GatyoU32(ImVec4(1, 1, 1, 1)));
	GatyoShadeVerts(dl, start, dl->VtxBuffer.Size, true);   // palette-colored bubble: accent / flow / rainbow
	if (hovered) dl->AddCircleFilled(center, size * 0.5f, GatyoU32(GatyoAlpha(p.accent, 0.35f)));
	dl->AddCircle(center, size * 0.5f - 2.0f * scaleGlobal, IM_COL32(255, 255, 255, 230), 0, 2.5f * scaleGlobal);
	const char* glyph = "A";
	float glyphScale = (size * 0.62f) / ImGui::GetFontSize();
	ImGui::SetWindowFontScale(glyphScale);
	ImVec2 textSize = ImGui::CalcTextSize(glyph);
	dl->AddText(ImVec2(g_bubblePos.x + (size - textSize.x) * 0.5f, g_bubblePos.y + (size - textSize.y) * 0.5f), IM_COL32(255, 255, 255, 255), glyph);
	ImGui::SetWindowFontScale(1.0f);
	ImGui::End();
}

// Touch-passthrough rectangle for the Java overlay: full screen while the
// panel is open, the bubble while it is closed.
static void bounds(int& x, int& y, int& w, int& h) {
    if (panic) { x = y = w = h = 0; return; }
    if (g_open && !g_collapsed) { x = 0; y = 0; w = screenWidth; h = screenHeight; return; }
    if (g_open) { x = g_stripX; y = g_stripY; w = g_stripW; h = g_stripH; return; }
    float size = std::clamp(screenHeight * 0.13f, 84.0f, 150.0f);
    x = (int)g_bubblePos.x; y = (int)g_bubblePos.y; w = (int)size; h = (int)size;
}

static void draw() {
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) g_dragged = false;
    GatyoApplyTheme();
    tickConfigAutosave();
    if (panic || !g_open) {
        g_wasOpen = false;
        g_panelShownTime = -1.0;
        g_collapsed = false;
        if (!panic && !g_open) drawBubble();
        return;
    }
    ImGuiIO& io = ImGui::GetIO();
    std::string query = trSearch();
    // Backdrop
    if (!g_wasOpen) g_bgImageTried = false;
    g_wasOpen = true;
    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(io.DisplaySize, ImGuiCond_Always);
    ImGuiWindowFlags backdropFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav;
    if (!g_collapsed) {
        if (ImGui::Begin("##astral_backdrop", nullptr, backdropFlags)) {
            ImDrawList* backdrop = ImGui::GetWindowDrawList();
            backdrop->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(4, 3, 8, 150));
            if (astralUiBgImage) {
                if (!g_bgImageTried) loadUiBgImage();
                if (g_bgImageTexture) {
                    float alpha = std::clamp(astralUiBgImageOpacity, 0.0f, 1.0f);
                    backdrop->AddImage((ImTextureID)(intptr_t)g_bgImageTexture, ImVec2(0, 0), io.DisplaySize, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, (ImU32)(alpha * 255.0f)));
                }
            }
        }
        ImGui::End();
    }

    // Classic board replaces the panel window entirely (same dimmed backdrop and bubble).
    if (uiClassicLayout) {
        g_collapsed = false;  // classic has no global collapse; touch rect stays full-screen
        DrawClassicBoard();
        return;
    }

    // The panel window
    ImVec2 windowSize(std::min(screenWidth / 2.2f * astralGuiScale, screenWidth * 0.96f), std::min(screenHeight / 1.3f * astralGuiScale, screenHeight * 0.94f));
    ImVec2 center(screenWidth * 0.5f, screenHeight * 0.5f);
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(windowSize, ImGuiCond_Always);
    char title[96];
    snprintf(title, sizeof(title), "Astral | Minecraft 1.21.111 (%s)###AstralMain", kAstralArch);
    if (g_panelShownTime < 0.0) g_panelShownTime = ImGui::GetTime();
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, GatyoTransition(g_panelShownTime, 0.35f));
    // Collapsing the panel to its title strip is the minimize affordance; the
    // overlay follows it (no dim, strip-only touch rect). Tap the title bar to
    // collapse/expand.
    bool panelOpen = ImGui::Begin(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    g_collapsed = !panelOpen;
    {
        ImVec2 pos = ImGui::GetWindowPos();
        ImVec2 size = ImGui::GetWindowSize();
        g_stripX = (int)pos.x; g_stripY = (int)pos.y; g_stripW = (int)size.x; g_stripH = (int)size.y;
        // Tap on the title bar collapses or expands the panel
        ImGuiContext& g = *GImGui;
        ImGuiWindow* panel = ImGui::GetCurrentWindow();
        if (panel) {
            ImRect bar = panel->TitleBarRect();
            float slop = 14.0f * scaleGlobal;
            bool tapped = ImGui::IsMouseReleased(ImGuiMouseButton_Left) && g.ActiveIdPreviousFrame == panel->MoveId &&
                          bar.Contains(g.IO.MouseClickedPos[ImGuiMouseButton_Left]) && g.IO.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < slop * slop;
            if (tapped) panel->WantCollapseToggle = true;
        }
    }
    if (panelOpen) {
        GatyoPalette palette = GatyoGetPalette();

        // flow gradient underline under the title bar
        ImRect titleBar = ImGui::GetCurrentWindow()->TitleBarRect();
        ImDrawList* windowDraw = ImGui::GetWindowDrawList();
        int flowStart = windowDraw->VtxBuffer.Size;
        windowDraw->AddRectFilled(ImVec2(titleBar.Min.x, titleBar.Max.y - 2.0f * scaleGlobal), titleBar.Max, GatyoU32(ImVec4(1, 1, 1, 1)));
        GatyoShadeVerts(windowDraw, flowStart, windowDraw->VtxBuffer.Size, false);

        DrawSidebar(ImMin(235.0f * scaleGlobal * astralGuiScale, windowSize.x * 0.38f));

        ImGui::SameLine();
        ImVec2 startVertical = ImGui::GetCursorScreenPos();
        startVertical.y = titleBar.Max.y;
        ImVec2 endVertical(startVertical.x, ImGui::GetWindowPos().y + ImGui::GetWindowHeight());
        windowDraw->AddLine(startVertical, endVertical, GatyoU32(GatyoAlpha(palette.border, 0.8f)), ImMax(1.0f, scaleGlobal * 1.5f));
        ImGui::SameLine(0, ImGui::GetStyle().ItemSpacing.x * 2.0f);

        if (g_page != g_lastPage) {
            g_lastPage = g_page;
            g_pageSwitchTime = ImGui::GetTime();
        }
        float pageFade = GatyoTransition(g_pageSwitchTime, 0.25f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * pageFade);
        ImGui::BeginChild("##astral_content", ImVec2(0, 0), false);

        DrawSearchField(ImGui::GetContentRegionAvail().x);
        ImGui::Dummy(ImVec2(0, 2.0f * scaleGlobal));
        if (searchActive()) {
            DrawSearchResults();
        } else {
            DrawPageHeader(g_page);
            DrawFavoritesStrip();
            if (g_page == PAGE_APPEARANCE) {
                DrawAppearancePage();
            } else {
                DrawModuleRows(g_page, query);
            }
        }
        TouchScroll();
        ImGui::EndChild();
        ImGui::PopStyleVar();
    }
    ImGui::End();
    ImGui::PopStyleVar();
}


}
