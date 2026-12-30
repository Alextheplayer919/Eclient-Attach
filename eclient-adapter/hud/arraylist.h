#pragma once
// Array List HUD, reimplemented for E-Client: enabled modules listed on the
// right edge of the screen, widest first, with a slide-and-fade
// animation when they are toggled. Reads the same module tables as the menu.
#include <unordered_map>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
namespace eclient_arraylist {
static const int kCategories[] = {0, 1, 2, 4, 6, 7};
static std::unordered_map<std::string, float> g_fade;
struct Entry { std::string name; float width; };
static std::vector<Entry> collect() {
    std::vector<Entry> entries;
    for (int cat : kCategories) {
        int count = 0;
        eclient_module_menu::Module* modules = eclient_module_menu::list(cat, count);
        for (int i = 0; i < count; i++) {
            const eclient_module_menu::Module& m = modules[i];
            if (std::string(m.name) == "Array List") continue;  // never list itself
            if (!eclient_module_menu::shortcutState(m)) continue;
            entries.push_back({m.name, ImGui::CalcTextSize(m.name).x});
        }
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.width > b.width; });
    return entries;
}
static void draw() {
    if (!eclient_module_menu::arrayList) return;
    std::vector<Entry> entries = collect();
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* draw_list = ImGui::GetBackgroundDrawList();
    float delta = io.DeltaTime;
    const float padY = 4.0f * scaleGlobal, padX = 10.0f * scaleGlobal, bar = 3.0f * scaleGlobal;
    float fontSize = ImGui::GetFontSize();
    float rowHeight = fontSize + padY * 2.0f;
    float margin = 8.0f * scaleGlobal;
    float y = margin;
    // Advance the fade state for everything that was enabled recently, and
    // also for modules that stopped being enabled so they can fade out.
    for (auto& kv : g_fade) {
        bool stillOn = false;
        for (auto& e : entries) if (e.name == kv.first) { stillOn = true; break; }
        kv.second += stillOn ? delta * 5.0f : -delta * 5.0f;
        kv.second = std::clamp(kv.second, 0.0f, 1.0f);
    }
    for (auto& e : entries) if (g_fade.find(e.name) == g_fade.end()) g_fade.emplace(e.name, 0.0f);
    for (auto& e : entries) {
        float& alpha = g_fade[e.name];
        if (!eclientUiAnimations) alpha = 1.0f;
        if (alpha <= 0.02f) continue;
        float slide = eclientUiAnimations ? (1.0f - alpha) * 48.0f * scaleGlobal : 0.0f;
        float textY = y;
        float w = e.width + padX * 2.0f + bar;
        float right = (float)screenWidth - margin + slide;
        float left = right - w;
        int bgAlpha = (int)(140 * alpha);
        int accentAlpha = (int)(255 * alpha);
        int textAlpha = (int)(255 * alpha);
        draw_list->AddRectFilled(ImVec2(left, textY), ImVec2(right, textY + rowHeight), IM_COL32(8, 6, 12, bgAlpha), 4.0f);
        draw_list->AddRectFilled(ImVec2(right - bar, textY), ImVec2(right, textY + rowHeight), IM_COL32(179, 0, 255, accentAlpha), 4.0f);
        draw_list->AddText(ImVec2(left + padX, textY + padY), IM_COL32(245, 245, 250, textAlpha), e.name.c_str());
        y += rowHeight + 2.0f * scaleGlobal;
    }
    for (auto it = g_fade.begin(); it != g_fade.end();) {
        if (it->second <= 0.02f) it = g_fade.erase(it); else ++it;
    }
}
}
