#pragma once
// Kyrie ClickGUI: the default ClickGUI. Six cyan-headed category columns in
// one row from the top of the screen, near-black translucent module rows with
// a white pixel-font name and a "+" expander, and a bottom-center
// "Search for Module" bar. No modal frame and no Close button; the reopen
// bubble and the older Astral panel stay in panel_gatyo.h.
// Included after panel_gatyo.h (which is included after module_menu.h, whose
// build-time copy declares g_kyrieExtraRects for the search bar touch rect).
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cmath>

namespace astral_kyrie {
static const char* const kKyrieSearchHint = "Search for Module";
// ---------------------------------------------------------------------------
// Kyrie ClickGUI: six vertical category columns in one row from the top of
// the screen, solid cyan headers with dark pixel text, near-black translucent
// rows with a white module name and a small "+" expander, and a bottom-center
// "Search for Module" bar. This is the default ClickGUI.
// ---------------------------------------------------------------------------
static bool g_kyrieLayout = true;   // Kyrie is the default; Astral panel code stays below
static std::unordered_map<std::string, bool> g_kyrieExpanded;
static std::string g_kyriePopupKey;  // "" none, "appearance", or "col:row"
static int g_kyriePopupCol = 0;

static bool gameLoading() { return astralGameLoading.load(); }

struct KyrieRowSpec { const char* label; const char* moduleName; };
struct KyrieColumnSpec { const char* title; const KyrieRowSpec* rows; int count; };

static const KyrieRowSpec kKyrieCombatRows[] = {
	{"Surround", nullptr}, {"AnchorAura", nullptr}, {"AutoTrap", nullptr},
	{"AutoCrystal", "Crystal Aura"}, {"KillAura", "KillAura"},
};
static const KyrieRowSpec kKyrieMovementRows[] = {
	{"Speed", "Speed"}, {"Blink", nullptr}, {"EnemyTP", nullptr}, {"AutoTravel", nullptr},
	{"Velocity", nullptr}, {"NoSlow", "No SlowDown"}, {"Step", "Step"}, {"ReverseStep", nullptr},
	{"Spider", nullptr}, {"ElytraFly", nullptr}, {"Jetpack", nullptr}, {"Clip", nullptr},
	{"NoClip", "Noclip"},
};
static const KyrieRowSpec kKyrieRenderRows[] = {
	{"HitboxESP", "HitBox"}, {"NameTags", nullptr}, {"LogSpot", "Log Spot"}, {"StorageESP", nullptr},
	{"Search", nullptr}, {"Chams", "Chams"}, {"FakePlayer", "Fake player"}, {"Chat", "Chat"},
	{"PaperDoll", "Paperdoll"}, {"BreakIndicators", nullptr}, {"ServerBox", nullptr},
	{"HoleESP", "Hole ESP"}, {"Trajectories", nullptr}, {"FullBright", "FullBright"},
	{"NoRender", "No Render"}, {"CustomFov", "Unlimited FOV"}, {"Animations", "UI Animations"},
	{"ViewModel", nullptr}, {"Ambience", nullptr},
};
static const KyrieRowSpec kKyrieHudRows[] = {
	{"Watermark", "Watermark"}, {"FPS", "FPS Graph"}, {"Arraylist", "Array List"},
	{"Coordinates", "Show Position"}, {"Direction", "Info Panel"},
	{"Server", nullptr}, {"Armor", nullptr}, {"Effects", nullptr},
};
static const KyrieRowSpec kKyriePlayerRows[] = {
	{"Offhand", nullptr}, {"Replenish", nullptr}, {"Autokit", nullptr}, {"SelfTrap", nullptr},
	{"PopCounter", "Pop Counter"}, {"Schematics", "Schematic Preview"}, {"PacketMine", nullptr},
	{"Nuker", nullptr}, {"Scaffold", nullptr}, {"Platformer", nullptr},
};
static const KyrieRowSpec kKyrieClientRows[] = {
	{"HUD Editor", "Keybinds"}, {"Configs", "Config"}, {"Fonts", "Font size"},
	{"Colors", nullptr}, {"Settings", nullptr},
};
static const KyrieColumnSpec kKyrieColumns[6] = {
	{"COMBAT", kKyrieCombatRows, IM_ARRAYSIZE(kKyrieCombatRows)},
	{"MOVEMENT", kKyrieMovementRows, IM_ARRAYSIZE(kKyrieMovementRows)},
	{"RENDER", kKyrieRenderRows, IM_ARRAYSIZE(kKyrieRenderRows)},
	{"HUD", kKyrieHudRows, IM_ARRAYSIZE(kKyrieHudRows)},
	{"PLAYER", kKyriePlayerRows, IM_ARRAYSIZE(kKyriePlayerRows)},
	{"CLIENT", kKyrieClientRows, IM_ARRAYSIZE(kKyrieClientRows)},
};

struct KyrieGeom {
	float margin, gap, colW, top, headerH, rowH, rowGap, bottom;
	float searchW, searchH, searchX, searchY;
};

static KyrieGeom kyrieLayout() {
	KyrieGeom g;
	g.margin = std::max(4.0f, 8.0f * scaleGlobal);
	g.gap = std::max(4.0f, 8.0f * scaleGlobal);
	float usable = std::max(60.0f, screenWidth - g.margin * 2.0f - g.gap * 5.0f);
	g.colW = usable / 6.0f;
	g.top = std::max(2.0f, 4.0f * scaleGlobal);
	float font = ImGui::GetFontSize();
	g.headerH = std::max(font * 1.35f, std::min(46.0f * std::max(0.6f, scaleGlobal), font * 1.85f));
	g.searchH = std::max(28.0f, font * 1.55f);
	float maxSearchW = screenWidth - g.margin * 2.0f;
	float wantSearchW = std::min(screenWidth * 0.46f, 620.0f * std::max(0.6f, scaleGlobal * astralGuiScale));
	g.searchW = std::clamp(wantSearchW, std::min(maxSearchW, 240.0f), std::max(std::min(maxSearchW, 240.0f), 620.0f * std::max(0.6f, scaleGlobal * astralGuiScale)));
	g.searchW = std::min(g.searchW, maxSearchW);
	g.searchX = (screenWidth - g.searchW) * 0.5f;
	g.searchY = screenHeight - g.margin - g.searchH;
	g.rowGap = std::max(1.5f, 2.0f * scaleGlobal);
	int maxRows = 19;   // the Render column has the most rows
	float reserve = g.searchH + g.margin * 2.5f;
	float avail = screenHeight - reserve - g.top - g.headerH - g.gap * 0.75f - (maxRows - 1) * g.rowGap;
	g.rowH = std::clamp(avail / maxRows, 16.0f, 36.0f * std::max(0.65f, scaleGlobal));
	g.bottom = g.top + g.headerH + g.gap * 0.75f + maxRows * g.rowH + (maxRows - 1) * g.rowGap;
	g.bottom = std::min(g.bottom, g.searchY - g.gap);
	return g;
}

// Measure a text at `wanted` size and shrink it only when it would not fit.
static float kyrieFitTextSize(const char* text, float wanted, float maxWidth) {
	if (!text || !*text) return wanted;
	float base = ImGui::GetFontSize();
	if (base <= 0.0f) return std::max(6.0f, wanted);
	float w = ImGui::CalcTextSize(text).x * (wanted / base);
	if (w > maxWidth && w > 0.0f) wanted *= maxWidth / w;
	return std::max(6.0f, wanted);
}

static float kyrieRowFont(float rowH) {
	float base = ImGui::GetFontSize();
	return std::max(8.0f, std::min(base * 0.86f, rowH * 0.62f));
}

static astral_module_menu::Module* kyrieFindModule(const char* name) {
	if (!name) return nullptr;
	static const int cats[] = {0, 1, 2, 4, 6, 7};
	for (int cat : cats) {
		int count = 0;
		astral_module_menu::Module* modules = astral_module_menu::list(cat, count);
		for (int i = 0; i < count; i++)
			if (modules[i].name && std::string(modules[i].name) == name) return modules + i;
	}
	return nullptr;
}

static void KyrieDrawRow(ImDrawList* dl, int colIndex, int rowIndex, const KyrieRowSpec& spec,
                         ImVec2 pos, float width, float height, float fontSize, int idOffset, bool& consumed) {
	char key[24];
	snprintf(key, sizeof(key), "%d:%d", colIndex, rowIndex);
	astral_module_menu::Module* mod = kyrieFindModule(spec.moduleName);
	bool expanded = g_kyrieExpanded.count(key) && g_kyrieExpanded[key];
	bool popupHere = g_kyriePopupKey == key || (g_kyriePopupKey == "appearance" && (std::string(spec.label) == "Colors" || std::string(spec.label) == "Settings"));
	bool isAppearanceRow = std::string(spec.label) == "Colors" || std::string(spec.label) == "Settings";
	bool referenceSelected = std::string(spec.label) == "Fonts" || isAppearanceRow;
	bool enabled = mod && astral_module_menu::shortcutState(*mod);
	bool cyanFill = referenceSelected || (isAppearanceRow && g_kyriePopupKey == "appearance");

	ImVec2 end(pos.x + width, pos.y + height);
	float plusW = std::max(20.0f, height * 0.85f);
	float rounding = std::max(1.0f, 2.0f * scaleGlobal);

	ImGui::PushID(idOffset + colIndex * 1000 + rowIndex);
	ImGui::SetCursorScreenPos(pos);
	ImGui::InvisibleButton("##row", ImVec2(std::max(1.0f, width - plusW), height));
	bool rowHovered = ImGui::IsItemHovered();
	if (ImGui::IsItemClicked()) {
		consumed = true;
		if (mod && astral_module_menu::shortcutSupported(*mod)) astral_module_menu::shortcutToggle(*mod);
		else if (mod) { g_kyriePopupKey = key; g_kyriePopupCol = colIndex; }
		else if (isAppearanceRow) { g_kyriePopupKey = "appearance"; g_kyriePopupCol = colIndex; }
	}
	ImGui::SetCursorScreenPos(ImVec2(pos.x + width - plusW, pos.y));
	ImGui::InvisibleButton("##plus", ImVec2(plusW, height));
	bool plusHovered = ImGui::IsItemHovered();
	if (ImGui::IsItemClicked()) {
		consumed = true;
		if (isAppearanceRow) {
			g_kyriePopupKey = g_kyriePopupKey == "appearance" ? "" : "appearance";
			g_kyriePopupCol = colIndex;
		} else if (mod) {
			if (g_kyriePopupKey == key) g_kyriePopupKey.clear();
			else { g_kyriePopupKey = key; g_kyriePopupCol = colIndex; }
		}
	}
	ImGui::PopID();

	ImU32 rowBg = cyanFill ? IM_COL32(46, 216, 216, 240) : IM_COL32(7, 11, 20, 230);
	if (!cyanFill && (rowHovered || plusHovered)) rowBg = IM_COL32(16, 24, 40, 238);
	dl->AddRectFilled(pos, end, rowBg, rounding);
	if (!cyanFill && (enabled || expanded || popupHere))
		dl->AddRectFilled(pos, ImVec2(pos.x + std::max(2.0f, 2.5f * scaleGlobal), end.y), IM_COL32(46, 216, 216, 255));
	ImU32 textCol = cyanFill ? IM_COL32(6, 14, 22, 255) : IM_COL32(246, 248, 252, 255);
	float nameSize = kyrieFitTextSize(spec.label, fontSize, std::max(8.0f, width - plusW - 12.0f * scaleGlobal));
	float nameX = pos.x + std::max(4.0f, 8.0f * scaleGlobal);
	float nameY = pos.y + (height - nameSize) * 0.5f;
	dl->PushClipRect(pos, ImVec2(pos.x + width - plusW, end.y), true);
	dl->AddText(ImGui::GetFont(), nameSize, ImVec2(nameX, nameY), textCol, spec.label);
	dl->PopClipRect();

	float pcx = pos.x + width - plusW * 0.5f;
	float pcy = pos.y + height * 0.5f;
	float arm = std::max(3.0f, height * 0.16f);
	float thick = std::max(1.2f, 1.8f * scaleGlobal);
	ImU32 plusCol = cyanFill ? IM_COL32(6, 14, 22, 255) : IM_COL32(235, 240, 248, 235);
	dl->AddLine(ImVec2(pcx - arm, pcy), ImVec2(pcx + arm, pcy), plusCol, thick);
	if (!expanded && !popupHere) dl->AddLine(ImVec2(pcx, pcy - arm), ImVec2(pcx, pcy + arm), plusCol, thick);
}

static void DrawKyriePopup(const KyrieGeom& geom, bool& consumed) {
	if (g_kyriePopupKey.empty()) return;
	float colX = geom.margin + g_kyriePopupCol * (geom.colW + geom.gap);
	float popupW = std::min(screenWidth - geom.margin * 2.0f, std::max(220.0f, geom.colW * 1.55f));
	float popupX = colX + geom.colW + geom.gap;
	if (popupX + popupW > screenWidth - geom.margin) popupX = colX - popupW - geom.gap;
	popupX = std::clamp(popupX, geom.margin, std::max(geom.margin, screenWidth - geom.margin - popupW));
	float popupH = std::clamp(screenHeight * 0.55f, 170.0f, 560.0f * std::max(0.6f, scaleGlobal));
	float popupY = std::clamp(geom.top + geom.headerH + geom.gap, geom.top, std::max(geom.top, screenHeight - geom.margin - popupH));
	ImGui::SetNextWindowPos(ImVec2(popupX, popupY), ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(popupW, popupH), ImGuiCond_Always);
	ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(7 / 255.f, 11 / 255.f, 20 / 255.f, 0.97f));
	ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(46 / 255.f, 216 / 255.f, 216 / 255.f, 0.9f));
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(246 / 255.f, 248 / 255.f, 252 / 255.f, 1.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 2.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f * scaleGlobal, 8.0f * scaleGlobal));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, std::max(1.0f, scaleGlobal));
	ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
	                          ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar;
	if (ImGui::Begin("##kyrie_settings", nullptr, flags)) {
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) consumed = true;
		if (g_kyriePopupKey == "appearance") {
			astral_panel::DrawAppearancePage();
		} else {
			int col = 0, row = 0;
			if (sscanf(g_kyriePopupKey.c_str(), "%d:%d", &col, &row) == 2 && col >= 0 && col < 6) {
				const KyrieColumnSpec& column = kKyrieColumns[col];
				if (row >= 0 && row < column.count) {
					astral_module_menu::Module* mod = kyrieFindModule(column.rows[row].moduleName);
					if (mod) astral_module_menu::settingsPanel(*mod, ImVec4(0.18f, 0.85f, 0.85f, 1.0f));
					else ImGui::TextUnformatted("No settings for this module.");
				}
			}
		}
		astral_panel::TouchScroll();
	}
	ImGui::End();
	ImGui::PopStyleVar(4);
	ImGui::PopStyleColor(3);
}

static void DrawKyrieSearchResults(ImDrawList* dl, const KyrieGeom& geom, float& outX, float& outY, float& outW, float& outH, bool& consumed) {
	std::string query = astral_panel::trSearch();
	for (auto& c : query) c = (char)std::tolower((unsigned char)c);
	struct Hit { int col, row; };
	std::vector<Hit> hits;
	for (int c = 0; c < 6; c++) {
		for (int r = 0; r < kKyrieColumns[c].count; r++) {
			std::string name = kKyrieColumns[c].rows[r].label;
			for (auto& ch : name) ch = (char)std::tolower((unsigned char)ch);
			if (name.find(query) != std::string::npos) hits.push_back({c, r});
		}
	}
	float rowH = std::max(20.0f, geom.rowH * 0.9f);
	float pad = std::max(4.0f, 6.0f * scaleGlobal);
	int shown = std::min((int)hits.size(), 8);
	float h = pad * 2.0f + std::max(1, shown) * (rowH + geom.rowGap) - (shown > 0 ? geom.rowGap : 0.0f);
	h = std::min(h, std::max(44.0f, geom.searchY - geom.top - geom.gap));
	float x = geom.searchX, w = geom.searchW, y = geom.searchY - geom.gap - h;
	outX = x; outY = y; outW = w; outH = h;
	dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(7, 11, 20, 240), std::max(1.0f, 2.0f * scaleGlobal));
	dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(46, 216, 216, 140), std::max(1.0f, 2.0f * scaleGlobal), 0, std::max(1.0f, scaleGlobal));
	float fontSize = kyrieRowFont(rowH);
	if (hits.empty()) {
		dl->AddText(ImGui::GetFont(), fontSize, ImVec2(x + pad * 2.0f, y + pad + (rowH - fontSize) * 0.5f), IM_COL32(220, 226, 236, 220), "No matching modules");
		return;
	}
	float ry = y + pad;
	for (int i = 0; i < shown; i++) {
		const KyrieRowSpec& spec = kKyrieColumns[hits[i].col].rows[hits[i].row];
		KyrieDrawRow(dl, hits[i].col, hits[i].row, spec, ImVec2(x + pad, ry), w - pad * 2.0f, rowH, fontSize, 500000, consumed);
		ry += rowH + geom.rowGap;
	}
}

static void DrawKyrieBoard() {
	if (screenWidth <= 0 || screenHeight <= 0) return;
	astral_panel::g_collapsed = false;
	KyrieGeom geom = kyrieLayout();
	bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
	bool consumed = false;
	ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2((float)screenWidth, (float)screenHeight), ImGuiCond_Always);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
	ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
	                         ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus;
	if (!ImGui::Begin("##kyrie_root", nullptr, flags)) { ImGui::End(); ImGui::PopStyleColor(2); ImGui::PopStyleVar(); return; }
	ImDrawList* dl = ImGui::GetWindowDrawList();
	float rowFont = kyrieRowFont(geom.rowH);
	for (int c = 0; c < 6; c++) {
		const KyrieColumnSpec& col = kKyrieColumns[c];
		float x = geom.margin + c * (geom.colW + geom.gap);
		ImVec2 hMin(x, geom.top), hMax(x + geom.colW, geom.top + geom.headerH);
		dl->AddRectFilled(hMin, hMax, IM_COL32(46, 216, 216, 255), std::max(1.0f, 2.0f * scaleGlobal));
		float headerFont = kyrieFitTextSize(col.title, ImGui::GetFontSize() * 1.02f, std::max(10.0f, geom.colW - std::max(6.0f, 8.0f * scaleGlobal)));
		float hw = ImGui::CalcTextSize(col.title).x * (headerFont / std::max(1.0f, ImGui::GetFontSize()));
		dl->AddText(ImGui::GetFont(), headerFont, ImVec2(x + (geom.colW - hw) * 0.5f, geom.top + (geom.headerH - headerFont) * 0.5f), IM_COL32(6, 14, 22, 255), col.title);
		float y = geom.top + geom.headerH + geom.gap * 0.75f;
		for (int r = 0; r < col.count; r++) {
			KyrieDrawRow(dl, c, r, col.rows[r], ImVec2(x, y), geom.colW, geom.rowH, rowFont, 0, consumed);
			y += geom.rowH + geom.rowGap;
		}
	}
	// Bottom-center search bar (no Close button, no modal frame).
	ImVec2 sMin(geom.searchX, geom.searchY), sMax(geom.searchX + geom.searchW, geom.searchY + geom.searchH);
	ImGui::PushID(900000);
	ImGui::SetCursorScreenPos(sMin);
	ImGui::InvisibleButton("##kyrie_search", ImVec2(geom.searchW, geom.searchH));
	bool searchHovered = ImGui::IsItemHovered();
	if (ImGui::IsItemClicked()) { consumed = true; astral_panel::g_searchEditRequest.store(1); }
	ImGui::PopID();
	dl->AddRectFilled(sMin, sMax, IM_COL32(7, 11, 20, 238), std::max(1.0f, 2.0f * scaleGlobal));
	dl->AddRect(sMin, sMax, searchHovered ? IM_COL32(46, 216, 216, 230) : IM_COL32(46, 216, 216, 130), std::max(1.0f, 2.0f * scaleGlobal), 0, std::max(1.0f, scaleGlobal * 1.2f));
	std::string query = astral_panel::trSearch();
	const char* shownText = query.empty() ? kKyrieSearchHint : query.c_str();
	float sFont = kyrieFitTextSize(shownText, kyrieRowFont(geom.rowH) * 1.02f, geom.searchW - 16.0f * std::max(0.5f, scaleGlobal));
	float sw = ImGui::CalcTextSize(shownText).x * (sFont / std::max(1.0f, ImGui::GetFontSize()));
	float sx = query.empty() ? geom.searchX + (geom.searchW - sw) * 0.5f : geom.searchX + std::max(6.0f, 10.0f * scaleGlobal);
	dl->PushClipRect(sMin, sMax, true);
	dl->AddText(ImGui::GetFont(), sFont, ImVec2(sx, geom.searchY + (geom.searchH - sFont) * 0.5f), query.empty() ? IM_COL32(226, 232, 242, 205) : IM_COL32(246, 248, 252, 255), shownText);
	dl->PopClipRect();
	// Extra touch rectangles for the search bar (and the results list while searching).
	char rectBuf[96];
	snprintf(rectBuf, sizeof(rectBuf), "%d|%d|%d|%d", (int)geom.searchX, (int)geom.searchY, (int)geom.searchW, (int)geom.searchH);
	g_kyrieExtraRects = rectBuf;
	if (!query.empty()) {
		float rx = 0, ry = 0, rw = 0, rh = 0;
		DrawKyrieSearchResults(dl, geom, rx, ry, rw, rh, consumed);
		char reBuf[96];
		snprintf(reBuf, sizeof(reBuf), ";%d|%d|%d|%d", (int)rx, (int)ry, (int)rw, (int)rh);
		g_kyrieExtraRects += reBuf;
	}
	ImGui::End();
	ImGui::PopStyleColor(2);
	ImGui::PopStyleVar();
	if (!g_kyriePopupKey.empty()) DrawKyriePopup(geom, consumed);
	// Tap outside the controls: close the settings popup first, else close the ClickGUI.
	if (clicked && !consumed) {
		if (!g_kyriePopupKey.empty()) g_kyriePopupKey.clear();
		else astral_panel::g_open = false;
	}
}


static void draw() {
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) astral_panel::g_dragged = false;
    GatyoApplyTheme();
    astral_panel::tickConfigAutosave();
    // Never draw over the game's loading/saving screen (its progress bar and
    // percentage belong to Minecraft, not to the ClickGUI).
    if (gameLoading()) {
        g_kyrieExtraRects.clear();
        astral_panel::g_wasOpen = false;
        astral_panel::g_panelShownTime = -1.0;
        return;
    }
    if (panic || !astral_panel::g_open) {
        g_kyrieExtraRects.clear();
        astral_panel::g_wasOpen = false;
        astral_panel::g_panelShownTime = -1.0;
        astral_panel::g_collapsed = false;
        if (!panic && !astral_panel::g_open) astral_panel::drawBubble();
        return;
    }
    DrawKyrieBoard();
}

// Touch-passthrough rectangle for the Java overlay: the panel block while the
// Kyrie board is open, the bubble while it is closed. The search bar (and its
// results list) are separate rectangles supplied through g_kyrieExtraRects.
static void bounds(int& x, int& y, int& w, int& h) {
    if (panic || gameLoading()) { x = y = w = h = 0; return; }
    if (astral_panel::g_open) {
        KyrieGeom geom = kyrieLayout();
        x = 0; y = 0; w = screenWidth;
        h = (int)std::clamp(geom.bottom + geom.gap * 0.5f, 1.0f, (float)screenHeight);
        return;
    }
    float size = std::clamp(screenHeight * 0.13f, 84.0f, 150.0f);
    x = (int)astral_panel::g_bubblePos.x; y = (int)astral_panel::g_bubblePos.y; w = (int)size; h = (int)size;
}
}
