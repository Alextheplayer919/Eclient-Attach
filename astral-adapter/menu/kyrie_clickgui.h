#pragma once
// Kyrie ClickGUI: the default ClickGUI. Six cyan-headed columns, one for each
// category of the client (Combat, Movement, Building, Visuals, Other, HUD).
// Every row is a real module taken from astral_module_menu::list(), so there
// are no placeholder rows. Near-black rows with white names and a "+", a
// bottom "Search for Module" bar, no modal frame and no Close button.
// Included after panel_gatyo.h, which is included after module_menu.h (whose
// build-time copy declares g_kyrieExtraRects for the search bar touch rect).
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cmath>

namespace astral_kyrie {
static const char* const kKyrieSearchHint = "Search for Module";
static bool g_kyrieLayout = true;   // Kyrie is the default; Astral panel code stays in panel_gatyo.h
static std::string g_kyriePopupKey;  // "" none, or "col:row"

static bool gameLoading() { return astralGameLoading.load(); }

struct KyrieColumnSpec { const char* title; int category; };
// Categories as defined by astral_module_menu::list().
static const KyrieColumnSpec kKyrieColumns[6] = {
	{"COMBAT", 1},
	{"MOVEMENT", 0},
	{"BUILDING", 2},
	{"VISUALS", 4},
	{"OTHER", 6},
	{"HUD", 7},
};

struct KyrieGeom {
	float margin, gap, colW, top, headerH, rowH, rowGap, rowsTop, rowsH, bottom;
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
	g.searchW = std::min(std::max(wantSearchW, std::min(maxSearchW, 240.0f)), maxSearchW);
	g.searchX = (screenWidth - g.searchW) * 0.5f;
	g.searchY = screenHeight - g.margin - g.searchH;
	g.rowGap = std::max(1.5f, 2.0f * scaleGlobal);
	g.rowsTop = g.top + g.headerH + g.gap * 0.75f;
	g.rowsH = std::max(24.0f, g.searchY - g.gap - g.rowsTop);
	int maxRows = 1;
	for (const KyrieColumnSpec& c : kKyrieColumns) {
		int count = 0;
		astral_module_menu::list(c.category, count);
		maxRows = std::max(maxRows, count);
	}
	float fit = (g.rowsH - (maxRows - 1) * g.rowGap) / maxRows;
	g.rowH = std::clamp(fit, 16.0f, 34.0f * std::max(0.65f, scaleGlobal));
	g.bottom = g.rowsTop + g.rowsH;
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
	return std::max(7.5f, std::min(base * 0.86f, rowH * 0.62f));
}

static astral_module_menu::Module* kyrieModuleAt(int col, int row) {
	if (col < 0 || col >= 6) return nullptr;
	int count = 0;
	astral_module_menu::Module* modules = astral_module_menu::list(kKyrieColumns[col].category, count);
	if (!modules || row < 0 || row >= count) return nullptr;
	return modules + row;
}

static void KyrieDrawRow(ImDrawList* dl, int colIndex, int rowIndex, astral_module_menu::Module& mod,
                         ImVec2 pos, float width, float height, float fontSize, int idOffset, bool& consumed) {
	char key[24];
	snprintf(key, sizeof(key), "%d:%d", colIndex, rowIndex);
	bool enabled = astral_module_menu::shortcutState(mod);
	bool expanded = g_kyriePopupKey == key;

	ImVec2 end(pos.x + width, pos.y + height);
	float plusW = std::max(18.0f, height * 0.8f);
	float rounding = std::max(1.0f, 2.0f * scaleGlobal);

	ImGui::PushID(idOffset + colIndex * 1000 + rowIndex);
	ImGui::SetCursorScreenPos(pos);
	ImGui::InvisibleButton("##row", ImVec2(std::max(1.0f, width - plusW), height));
	bool rowHovered = ImGui::IsItemHovered();
	if (ImGui::IsItemClicked()) {
		consumed = true;
		if (expanded) g_kyriePopupKey.clear();
		else if (astral_module_menu::shortcutSupported(mod)) astral_module_menu::shortcutToggle(mod);
		else { g_kyriePopupKey = key; }
	}
	ImGui::SetCursorScreenPos(ImVec2(pos.x + width - plusW, pos.y));
	ImGui::InvisibleButton("##plus", ImVec2(plusW, height));
	bool plusHovered = ImGui::IsItemHovered();
	if (ImGui::IsItemClicked()) {
		consumed = true;
		if (expanded) g_kyriePopupKey.clear();
		else g_kyriePopupKey = key;
	}
	ImGui::PopID();

	ImU32 rowBg = IM_COL32(7, 11, 20, 230);
	if (rowHovered || plusHovered) rowBg = IM_COL32(16, 24, 40, 238);
	dl->AddRectFilled(pos, end, rowBg, rounding);
	if (enabled || expanded)
		dl->AddRectFilled(pos, ImVec2(pos.x + std::max(2.0f, 2.5f * scaleGlobal), end.y), IM_COL32(46, 216, 216, 255));
	ImU32 textCol = IM_COL32(246, 248, 252, 255);
	float nameSize = kyrieFitTextSize(mod.name, fontSize, std::max(8.0f, width - plusW - 12.0f * scaleGlobal));
	float nameX = pos.x + std::max(4.0f, 8.0f * scaleGlobal);
	float nameY = pos.y + (height - nameSize) * 0.5f;
	dl->PushClipRect(pos, ImVec2(pos.x + width - plusW, end.y), true);
	dl->AddText(ImGui::GetFont(), nameSize, ImVec2(nameX, nameY), textCol, mod.name);
	dl->PopClipRect();

	float pcx = pos.x + width - plusW * 0.5f;
	float pcy = pos.y + height * 0.5f;
	float arm = std::max(3.0f, height * 0.16f);
	float thick = std::max(1.2f, 1.8f * scaleGlobal);
	ImU32 plusCol = IM_COL32(235, 240, 248, 235);
	dl->AddLine(ImVec2(pcx - arm, pcy), ImVec2(pcx + arm, pcy), plusCol, thick);
	if (!expanded) dl->AddLine(ImVec2(pcx, pcy - arm), ImVec2(pcx, pcy + arm), plusCol, thick);
}

static void DrawKyriePopup(const KyrieGeom& geom, bool& consumed) {
	if (g_kyriePopupKey.empty()) return;
	int col = 0, row = 0;
	if (sscanf(g_kyriePopupKey.c_str(), "%d:%d", &col, &row) != 2) { g_kyriePopupKey.clear(); return; }
	astral_module_menu::Module* mod = kyrieModuleAt(col, row);
	if (!mod) { g_kyriePopupKey.clear(); return; }
	float colX = geom.margin + col * (geom.colW + geom.gap);
	float popupW = std::min(screenWidth - geom.margin * 2.0f, std::max(240.0f, geom.colW * 1.7f));
	float popupX = colX + geom.colW + geom.gap;
	if (popupX + popupW > screenWidth - geom.margin) popupX = colX - popupW - geom.gap;
	popupX = std::clamp(popupX, geom.margin, std::max(geom.margin, screenWidth - geom.margin - popupW));
	float popupH = std::clamp(screenHeight * 0.60f, 180.0f, 580.0f * std::max(0.6f, scaleGlobal));
	float popupY = std::clamp(geom.rowsTop, geom.top, std::max(geom.top, screenHeight - geom.margin - popupH));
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
		astral_module_menu::settingsPanel(*mod, ImVec4(0.18f, 0.85f, 0.85f, 1.0f));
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
		int count = 0;
		astral_module_menu::Module* modules = astral_module_menu::list(kKyrieColumns[c].category, count);
		for (int r = 0; modules && r < count; r++) {
			std::string name = modules[r].name ? modules[r].name : "";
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
		astral_module_menu::Module* mod = kyrieModuleAt(hits[i].col, hits[i].row);
		if (!mod) continue;
		KyrieDrawRow(dl, hits[i].col, hits[i].row, *mod, ImVec2(x + pad, ry), w - pad * 2.0f, rowH, fontSize, 500000, consumed);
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

		int count = 0;
		astral_module_menu::Module* modules = astral_module_menu::list(col.category, count);
		float totalH = count > 0 ? count * geom.rowH + (count - 1) * geom.rowGap : 0.0f;
		ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(46 / 255.f, 216 / 255.f, 216 / 255.f, 0.55f));
		ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(46 / 255.f, 216 / 255.f, 216 / 255.f, 0.85f));
		ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, std::max(3.0f, 4.0f * scaleGlobal));
		ImGui::SetCursorScreenPos(ImVec2(x, geom.rowsTop));
		char childId[32];
		snprintf(childId, sizeof(childId), "##kyrie_col%d", c);
		if (ImGui::BeginChild(childId, ImVec2(geom.colW, geom.rowsH), false,
		                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav)) {
			ImDrawList* cdl = ImGui::GetWindowDrawList();
			ImVec2 base = ImGui::GetCursorScreenPos();
			for (int r = 0; r < count; r++) {
				KyrieDrawRow(cdl, c, r, modules[r], ImVec2(base.x, base.y + r * (geom.rowH + geom.rowGap)),
				             geom.colW, geom.rowH, rowFont, 0, consumed);
			}
			if (totalH > 0.0f) {
				ImGui::SetCursorPos(ImVec2(0.0f, totalH));
				ImGui::Dummy(ImVec2(1.0f, 1.0f));
			}
			astral_panel::TouchScroll();
		}
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(3);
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
	// Touches inside the panel block belong to the panel, not to "tap outside".
	ImVec2 mouse = ImGui::GetIO().MousePos;
	if (clicked && mouse.x >= 0 && mouse.x <= (float)screenWidth && mouse.y >= geom.top && mouse.y <= geom.bottom) consumed = true;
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
