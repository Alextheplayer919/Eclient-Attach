#pragma once
// One quiet line under a setting: says bluntly what the setting does.
// Uses the theme's TextDisabled color (mapped to the palette muted tone).
inline void astral_desc(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::SetWindowFontScale(0.82f);
    ImGui::TextWrapped("%s", text);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::PopStyleColor();
}
