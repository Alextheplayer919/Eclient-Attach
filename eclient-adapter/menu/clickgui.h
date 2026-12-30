#pragma once
// ClickGUI, reimplemented on E-Client's module system in the style of the
// system: one floating, draggable window per category, a top search bar that
// filters every module, a backdrop while open and a reopen bubble once closed.
// Settings are rendered inline, one module at a time, with the same controls
// as the classic page view (eclient_module_menu::settingsPanel).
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
namespace eclient_clickgui {
struct Category { int page; const char* name; };
static const std::array<Category, 6> kCategories = {{
    {0, "Movement"}, {1, "Combat"}, {2, "Building"}, {4, "Visuals"}, {6, "Other"}, {7, "HUD"},
}};
static bool g_open = true;
static bool g_wasOpen = true;
static bool g_dragged = false;
static bool g_layoutInit = false;
static bool g_bubbleInit = false;
static float g_winW[kCategories.size()] = {};
static ImVec2 g_winPos[kCategories.size()];
static bool g_winCollapsed[kCategories.size()] = {};
static ImVec2 g_bubblePos = ImVec2(0, 0);
static std::unordered_map<std::string, bool> g_expanded;
static std::string g_search;
static std::mutex g_searchMutex;
static std::atomic<int> g_searchEditRequest{-1};
static const char* const kHintSearch = "/  Search modules...";
static std::string trSearch() {
    std::lock_guard<std::mutex> lock(g_searchMutex);
    return g_search;
}
// Search bridge for the Android IME (mirrors the Quick Commands flow).
static int takeSearchEdit() { return g_searchEditRequest.exchange(-1); }
static std::string searchEditText() { return trSearch(); }
static void submitSearchEdit(const std::string& text) {
    std::lock_guard<std::mutex> lock(g_searchMutex);
    g_search = text;
    g_expanded.clear();
}
static bool matches(const std::string& query, const char* name) {
    if (query.empty()) return true;
    std::string q = query, n = name;
    for (auto& c : q) c = (char)std::tolower((unsigned char)c);
    for (auto& c : n) c = (char)std::tolower((unsigned char)c);
    return n.find(q) != std::string::npos;
}
static ImVec4 palBg() { return ImVec4(0.055f, 0.047f, 0.090f, 0.92f); }
static ImVec4 palPanel() { return ImVec4(0.085f, 0.075f, 0.135f, 0.96f); }
static ImVec4 palAccent() { return ImVec4(0.70f, 0.00f, 1.00f, 1.00f); }
static ImVec4 palAccentSoft() { return ImVec4(0.70f, 0.00f, 1.00f, 0.35f); }
static ImVec4 palText() { return ImVec4(0.96f, 0.96f, 0.98f, 1.00f); }
static ImVec4 palDim() { return ImVec4(0.62f, 0.60f, 0.72f, 1.00f); }
static ImU32 colU32(const ImVec4& v) { return ImGui::ColorConvertFloat4ToU32(v); }
static float headerHeight() { return 44.0f * scaleGlobal; }
static float topBarHeight() { return 60.0f * scaleGlobal; }
static float moduleRowHeight() { return 46.0f * scaleGlobal; }
static void initLayout() {
    if (g_layoutInit) return;
    float width = std::clamp(screenWidth * 0.165f, 240.0f * scaleGlobal, 380.0f * scaleGlobal);
    int columns = 3;
    for (size_t i = 0; i < kCategories.size(); i++) {
        int col = (int)i % columns, row = (int)i / columns;
        g_winW[i] = width;
        g_winPos[i] = ImVec2(screenWidth * 0.025f + col * (width + 18.0f * scaleGlobal),
                             topBarHeight() + 14.0f * scaleGlobal + row * (moduleRowHeight() * 6.0f + 18.0f * scaleGlobal));
        g_winCollapsed[i] = false;
    }
    g_layoutInit = true;
}
static void arrange() {
    g_layoutInit = false;
    initLayout();
    for (size_t i = 0; i < kCategories.size(); i++) g_winCollapsed[i] = false;
    g_expanded.clear();
}
static void bounds(int& x, int& y, int& w, int& h) {
    if (panic) { x = y = w = h = 0; return; }
    if (g_open) { x = 0; y = 0; w = screenWidth; h = screenHeight; return; }
    float size = std::clamp(screenHeight * 0.13f, 84.0f, 150.0f);
    x = (int)g_bubblePos.x; y = (int)g_bubblePos.y; w = (int)size; h = (int)size;
}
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
    if (!ImGui::Begin("##cg_bubble", nullptr, flags)) { ImGui::End(); return; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(g_bubblePos);
    ImGui::InvisibleButton("##cg_bubble-btn", ImVec2(size, size));
    bool hovered = ImGui::IsItemHovered();
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 12.0f * scaleGlobal)) {
        g_dragged = true;
        g_bubblePos.x += ImGui::GetIO().MouseDelta.x;
        g_bubblePos.y += ImGui::GetIO().MouseDelta.y;
    }
    if (ImGui::IsItemDeactivated() && !g_dragged) g_open = true;
    ImVec2 max(g_bubblePos.x + size, g_bubblePos.y + size);
    dl->AddCircleFilled(ImVec2(g_bubblePos.x + size * 0.5f, g_bubblePos.y + size * 0.5f), size * 0.5f, colU32(palAccent()));
    if (hovered) dl->AddCircleFilled(ImVec2(g_bubblePos.x + size * 0.5f, g_bubblePos.y + size * 0.5f), size * 0.5f, colU32(palAccentSoft()));
    dl->AddCircle(ImVec2(g_bubblePos.x + size * 0.5f, g_bubblePos.y + size * 0.5f), size * 0.5f - 2.0f * scaleGlobal, IM_COL32(255, 255, 255, 230), 0, 2.5f * scaleGlobal);
    const char* glyph = "E";
    ImVec2 textSize = ImGui::CalcTextSize(glyph);
    float glyphScale = (size * 0.62f) / ImGui::GetFontSize();
    ImGui::SetWindowFontScale(glyphScale);
    textSize = ImGui::CalcTextSize(glyph);
    dl->AddText(ImVec2(g_bubblePos.x + (size - textSize.x) * 0.5f, g_bubblePos.y + (size - textSize.y) * 0.5f), IM_COL32(255, 255, 255, 255), glyph);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::End();
}
static void drawWindow(size_t slot, const std::string& query) {
    initLayout();
    const Category& category = kCategories[slot];
    int count = 0;
    eclient_module_menu::Module* modules = eclient_module_menu::list(category.page, count);
    float width = g_winW[slot];
    float rowH = moduleRowHeight(), headerH = headerHeight();
    float contentH = std::max(headerH, screenHeight * 0.62f);
    float height = g_winCollapsed[slot] ? headerH : contentH;
    ImGui::SetNextWindowPos(g_winPos[slot], ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, headerH), ImVec2(width, screenHeight));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNav;
    char windowName[32];
    snprintf(windowName, sizeof(windowName), "##cg_win_%d", (int)slot);
    if (!ImGui::Begin(windowName, nullptr, flags)) { ImGui::End(); return; }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 origin = ImGui::GetWindowPos();
    // Header: drag to move, tap to collapse.
    dl->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + headerH), colU32(palPanel()));
    dl->AddRectFilled(ImVec2(origin.x, origin.y + headerH - 2.0f * scaleGlobal), ImVec2(origin.x + width, origin.y + headerH), colU32(palAccent()));
    float icon = headerH * 0.62f;
    float iconTop = (headerH - icon) * 0.5f;
    dl->AddRectFilled(ImVec2(origin.x + 10.0f * scaleGlobal, origin.y + iconTop), ImVec2(origin.x + 10.0f * scaleGlobal + icon, origin.y + iconTop + icon), colU32(palAccent()), 6.0f * scaleGlobal);
    char initial[2] = {category.name[0], 0};
    ImVec2 initialSize = ImGui::CalcTextSize(initial);
    dl->AddText(ImVec2(origin.x + 10.0f * scaleGlobal + (icon - initialSize.x) * 0.5f, origin.y + (headerH - initialSize.y) * 0.5f), IM_COL32(255, 255, 255, 255), initial);
    dl->AddText(ImVec2(origin.x + 10.0f * scaleGlobal + icon + 10.0f * scaleGlobal, origin.y + (headerH - ImGui::GetFontSize()) * 0.5f), colU32(palText()), category.name);
    const char* chevron = g_winCollapsed[slot] ? "+" : "-";
    ImVec2 chevronSize = ImGui::CalcTextSize(chevron);
    float chevronX = origin.x + width - chevronSize.x - 16.0f * scaleGlobal;
    dl->AddText(ImVec2(chevronX, origin.y + (headerH - chevronSize.y) * 0.5f), colU32(palText()), chevron);
    ImGui::SetCursorScreenPos(origin);
    ImGui::InvisibleButton("##cg_header-btn", ImVec2(width, headerH));
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 12.0f * scaleGlobal)) {
        g_dragged = true;
        g_winPos[slot].x += ImGui::GetIO().MouseDelta.x;
        g_winPos[slot].y += ImGui::GetIO().MouseDelta.y;
    }
    if (ImGui::IsItemDeactivated() && !g_dragged) g_winCollapsed[slot] = !g_winCollapsed[slot];
    if (!g_winCollapsed[slot]) {
        // Module rows.
        float childHeight = std::min(height - headerH, screenHeight * 0.62f);
        ImGui::BeginChild("##cg_modules", ImVec2(width, childHeight), false, ImGuiWindowFlags_NoMove);
        int shown = 0;
        for (int i = 0; i < count; i++) {
            eclient_module_menu::Module& module = modules[i];
            if (!matches(query, module.name)) continue;
            shown++;
            bool enabled = eclient_module_menu::shortcutState(module);
            char key[32];
            snprintf(key, sizeof(key), "%d:%d", category.page, i);
            bool expanded = g_expanded[key];
            ImGui::PushID(key);
            ImVec2 rowStart = ImGui::GetCursorScreenPos();
            // Row background.
            ImDrawList* rowDl = ImGui::GetWindowDrawList();
            ImVec2 rowEnd(rowStart.x + width, rowStart.y + rowH);
            bool rowHovered = false;
            ImGui::InvisibleButton("##cg_row", ImVec2(width - 44.0f * scaleGlobal, rowH));
            rowHovered = ImGui::IsItemHovered();
            if (rowHovered) rowDl->AddRectFilled(rowStart, rowEnd, colU32(palAccentSoft()));
            if (rowHovered && eclientUiTooltips && module.desc) ImGui::SetTooltip("%s", module.desc);
            // Enabled indicator dot.
            ImVec2 dotCenter(rowStart.x + 18.0f * scaleGlobal, rowStart.y + rowH * 0.5f);
            if (enabled) rowDl->AddCircleFilled(dotCenter, 6.0f * scaleGlobal, colU32(palAccent()));
            else rowDl->AddCircle(dotCenter, 6.0f * scaleGlobal, colU32(palDim()), 0, 1.5f * scaleGlobal);
            rowDl->AddText(ImVec2(rowStart.x + 34.0f * scaleGlobal, rowStart.y + (rowH - ImGui::GetFontSize()) * 0.5f), enabled ? colU32(palText()) : colU32(palDim()), module.name);
            if (ImGui::IsItemClicked()) {
                eclient_module_menu::shortcutToggle(module);
                enabled = eclient_module_menu::shortcutState(module);
            }
            // Expand chevron.
            ImGui::SameLine();
            ImGui::SetCursorScreenPos(ImVec2(rowStart.x + width - 40.0f * scaleGlobal, rowStart.y + (rowH - ImGui::GetFrameHeight()) * 0.5f));
            if (ImGui::ArrowButton("##cg_expand", expanded ? ImGuiDir_Down : ImGuiDir_Right)) g_expanded[key] = !expanded;
            ImGui::PopID();
            if (expanded) {
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
                ImGui::BeginChild("##cg_settings", ImVec2(width - 12.0f * scaleGlobal, 0), false, ImGuiWindowFlags_AlwaysAutoResize);
                ImGui::SetCursorPosX(10.0f * scaleGlobal);
                eclient_module_menu::settingsPanel(module);
                ImGui::EndChild();
                ImGui::PopStyleColor();
            }
        }
        if (shown == 0) ImGui::TextDisabled("No matching modules");
        ImGui::EndChild();
    }
    g_winPos[slot].x = std::clamp(g_winPos[slot].x, -width * 0.5f, screenWidth - width * 0.5f);
    g_winPos[slot].y = std::clamp(g_winPos[slot].y, 0.0f, screenHeight - headerH);
    ImGui::PopStyleVar();
    ImGui::End();
}
static void drawTopBar(const std::string& query) {
    float height = topBarHeight();
    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(screenWidth, height), ImGuiCond_Always);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav;
    if (!ImGui::Begin("##cg_topbar", nullptr, flags)) { ImGui::End(); return; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(screenWidth, height), colU32(palPanel()));
    dl->AddRectFilled(ImVec2(0, height - 2.0f * scaleGlobal), ImVec2(screenWidth, height), colU32(palAccent()));
    float pad = 14.0f * scaleGlobal;
    ImGui::SetCursorPos(ImVec2(pad, (height - ImGui::GetFontSize()) * 0.5f));
    dl->AddText(ImVec2(pad, (height - ImGui::GetFontSize()) * 0.5f), colU32(palAccent()), "E-CLIENT");
    float brandW = ImGui::CalcTextSize("E-CLIENT").x;
    // Search field: a button that opens the Android IME via the search bridge.
    float searchW = std::clamp(screenWidth * 0.34f, 260.0f * scaleGlobal, 560.0f * scaleGlobal);
    ImGui::SetCursorPos(ImVec2(pad + brandW + 24.0f * scaleGlobal, (height - ImGui::GetFrameHeight()) * 0.5f));
    std::string label = query.empty() ? std::string(kHintSearch) : ("/  " + query);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.03f, 0.03f, 0.06f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.12f, 0.10f, 0.18f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, query.empty() ? palDim() : palText());
    if (ImGui::Button((label).c_str(), ImVec2(searchW, ImGui::GetFrameHeight()))) g_searchEditRequest.store(1);
    ImGui::PopStyleColor(3);
    float x = pad + brandW + 24.0f * scaleGlobal + searchW + 12.0f * scaleGlobal;
    if (!query.empty()) {
        ImGui::SetCursorPos(ImVec2(x, (height - ImGui::GetFrameHeight()) * 0.5f));
        if (ImGui::Button("Clear##cg_clear")) submitSearchEdit(std::string());
        x += ImGui::GetItemRectSize().x + 12.0f * scaleGlobal;
    }
    // Arrange button.
    ImGui::SetCursorPos(ImVec2(x, (height - ImGui::GetFrameHeight()) * 0.5f));
    if (ImGui::Button("Arrange")) arrange();
    x += ImGui::GetItemRectSize().x + 12.0f * scaleGlobal;
    // Array list toggle.
    ImGui::SetCursorPos(ImVec2(x, (height - ImGui::GetFrameHeight()) * 0.5f));
    ImGui::PushStyleColor(ImGuiCol_Button, eclient_module_menu::arrayList ? palAccent() : ImVec4(0.14f, 0.12f, 0.20f, 1.0f));
    if (ImGui::Button("Array List")) eclient_module_menu::arrayList = !eclient_module_menu::arrayList;
    ImGui::PopStyleColor();
    x += ImGui::GetItemRectSize().x + 12.0f * scaleGlobal;
    // Close button.
    ImGui::SetCursorPos(ImVec2(screenWidth - 56.0f * scaleGlobal, (height - 36.0f * scaleGlobal) * 0.5f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.62f, 0.10f, 0.22f, 0.9f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.75f, 0.14f, 0.28f, 1.0f));
    if (ImGui::Button("X##cg_close", ImVec2(44.0f * scaleGlobal, 36.0f * scaleGlobal))) { g_open = false; g_dragged = false; }
    ImGui::PopStyleColor(2);
    ImGui::End();
}
static void draw() {
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) g_dragged = false;
    initLayout();
    if (panic || !g_open) {
        g_wasOpen = false;
        if (!panic && !g_open) drawBubble();
        return;
    }
    ImGuiIO& io = ImGui::GetIO();
    std::string query = trSearch();
    // Backdrop: dims the game and captures touches while the ClickGUI is open.
    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(io.DisplaySize, ImGuiCond_Always);
    ImGuiWindowFlags backdropFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav;
    if (!g_wasOpen) g_bgImageTried = false;  // pick up a new menu_bg image on the next open
    g_wasOpen = true;
    if (ImGui::Begin("##cg_backdrop", nullptr, backdropFlags)) {
        ImDrawList* backdrop = ImGui::GetWindowDrawList();
        backdrop->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(4, 3, 8, 150));
        if (eclientUiBgImage) {
            if (!g_bgImageTried) loadUiBgImage();
            if (g_bgImageTexture) {
                float alpha = std::clamp(eclientUiBgImageOpacity, 0.0f, 1.0f);
                backdrop->AddImage((ImTextureID)(intptr_t)g_bgImageTexture, ImVec2(0, 0), io.DisplaySize, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, (ImU32)(alpha * 255.0f)));
            }
        }
    }
    ImGui::End();
    drawTopBar(query);
    for (size_t slot = 0; slot < kCategories.size(); slot++) drawWindow(slot, query);
}
}
