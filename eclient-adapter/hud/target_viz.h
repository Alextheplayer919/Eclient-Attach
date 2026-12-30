#pragma once
// Target Visualize: colored wire box around the attack target acquired by
// the Gatyo KillAura (ported from the archived Gatyo source). Reads the AABB
// the tick loop publishes in gatyo_aura.h. Called from the overlay where the
// ESP world marks are queued; only while the aura is on, a rotation mode is
// selected and a target exists this frame.
namespace eclient_target_viz {

inline void draw(ImDrawList* draw_list, vec3_t cameraPos, glm::vec2 axisFov, glm::mat4 viewMatrix) {
    if (!eclient_gatyo_aura::enabled.load() || !eclient_gatyo_aura::gaxTargetVisualize.load()) return;
    if (eclient_gatyo_aura::rotationMode.load() < 1) return;
    if (!eclient_gatyo_aura::g_targetVizValid.load()) return;
    glm::vec2 displaySize((float)screenWidth, (float)screenHeight);
    glm::vec3 camPos(cameraPos.x, cameraPos.y, cameraPos.z);
    const eclient_gatyo_aura::GaxBox& b = eclient_gatyo_aura::g_targetVizBox;
    glm::vec3 corners[8] = {
        {b.lower.x, b.lower.y, b.lower.z}, {b.upper.x, b.lower.y, b.lower.z}, {b.upper.x, b.lower.y, b.upper.z}, {b.lower.x, b.lower.y, b.upper.z},
        {b.lower.x, b.upper.y, b.lower.z}, {b.upper.x, b.upper.y, b.lower.z}, {b.upper.x, b.upper.y, b.upper.z}, {b.lower.x, b.upper.y, b.upper.z},
    };
    glm::vec2 screen[8];
    for (int i = 0; i < 8; i++) {
        if (!OWorldToScreen(camPos, corners[i], screen[i], axisFov, displaySize, viewMatrix)) return;
    }
    static const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    const float* col = eclient_gatyo_aura::gaxTvColor;
    ImU32 color = ImGui::ColorConvertFloat4ToU32(ImVec4(col[0], col[1], col[2], col[3]));
    float thickness = ImMax(1.0f, 1.5f * scaleGlobal);
    for (const auto& e : edges) {
        draw_list->AddLine(ImVec2(screen[e[0]].x, screen[e[0]].y), ImVec2(screen[e[1]].x, screen[e[1]].y), color, thickness);
    }
}

}  // namespace eclient_target_viz
