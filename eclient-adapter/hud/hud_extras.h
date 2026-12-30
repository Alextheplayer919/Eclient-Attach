#pragma once
// E-Client HUD extras: watermark, session timer, FPS graph, info panel,
// Target HUD and waypoints. Shared toggle variables live in this header so
// the staged upstream sources (menu_utils.h, menu.h) can read them before
// the menu tables and settings panel exist in the translation unit.
//
// This file is included at the top of menu_utils.h by the prepare script.
// It must not reference anything defined later in that file.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <system_error>
#include <atomic>
#include <vector>
#include <string>
#include <mutex>
#include <algorithm>
#include <cmath>
#include <chrono>

bool eclientWatermark = false, eclientWmFps = true, eclientWmTps = true, eclientWmCoords = true, eclientWmVersion = true;
bool eclientCoordsDecimals = false, eclientSessionHud = false, eclientFpsGraph = false;
bool eclientTargetHud = false, eclientTargetHudFollow = false, eclientTargetHudCompare = true, eclientTargetHudTotems = true;
// Forward declaration of the pop counter; gatyo_pop.h is always included after
// this header in the client build.
namespace eclient_pop { inline int popsOf(const std::string& name); }
bool eclientInfoPanel = false, eclientInfoDirection = true, eclientInfoBps = true;
bool eclientWaypoints = false, eclientWaypointDistance = true;
bool eclientCustomFov = false, eclientEspHealthBar = false, eclientEspHealthGradient = false, eclientTracerGradient = false;
bool eclientNotifs = true, eclientUiAnimations = true;

namespace eclient_hud_extras {
// ---------------------------------------------------------------- tick / fps
static std::atomic<unsigned long long> g_tickCount{0};
static double g_tps = 20.0;
static unsigned long long g_tpsLastCount = 0;
static std::chrono::steady_clock::time_point g_tpsLastSample = std::chrono::steady_clock::now();

inline void noteTick() { g_tickCount.fetch_add(1, std::memory_order_relaxed); }

inline double ticksPerSecond() {
    auto now = std::chrono::steady_clock::now();
    double elapsed = std::chrono::duration<double>(now - g_tpsLastSample).count();
    if (elapsed >= 0.5) {
        unsigned long long count = g_tickCount.load(std::memory_order_relaxed);
        if (g_tpsLastSample.time_since_epoch().count() != 0) g_tps = double(count - g_tpsLastCount) / elapsed;
        g_tpsLastSample = now;
        g_tpsLastCount = count;
    }
    return g_tps;
}

static float g_frameHistory[120] = {};
static int g_frameIndex = 0;

inline void pushFrame(float dt) {
    g_frameHistory[g_frameIndex] = dt;
    g_frameIndex = (g_frameIndex + 1) % 120;
}

// ------------------------------------------------------------- movement probe
struct MovementProbe {
    bool have = false;
    float lastX = 0.0f, lastY = 0.0f, lastZ = 0.0f;
    std::chrono::steady_clock::time_point lastTime = std::chrono::steady_clock::now();
    float speed = 0.0f;   // smoothed blocks per second
    float dirX = 0.0f, dirZ = 0.0f;
};
static MovementProbe g_move;

inline void updateMovement() {
    auto now = std::chrono::steady_clock::now();
    double dt = std::chrono::duration<double>(now - g_move.lastTime).count();
    if (dt <= 0.0 || !std::isfinite(playerPosX)) { g_move.lastTime = now; return; }
    if (!g_move.have) {
        g_move.have = true;
        g_move.lastX = playerPosX; g_move.lastY = playerPosY; g_move.lastZ = playerPosZ;
        g_move.lastTime = now;
        return;
    }
    float dx = playerPosX - g_move.lastX, dz = playerPosZ - g_move.lastZ;
    double horizontal = std::sqrt(double(dx) * dx + double(dz) * dz);
    float instant = float(horizontal / dt);
    g_move.speed = g_move.speed * 0.85f + instant * 0.15f;
    if (horizontal > 0.01) {
        g_move.dirX = dx;
        g_move.dirZ = dz;
    } else if (dt > 0.25) {
        g_move.dirX = 0.0f;
        g_move.dirZ = 0.0f;
    }
    g_move.lastX = playerPosX; g_move.lastY = playerPosY; g_move.lastZ = playerPosZ;
    g_move.lastTime = now;
}

inline const char* movementDirection() {
    float len = std::sqrt(g_move.dirX * g_move.dirX + g_move.dirZ * g_move.dirZ);
    if (len < 0.01f || g_move.speed < 0.4f) return "-";
    float nx = g_move.dirX / len, nz = g_move.dirZ / len;
    // Bedrock axes: +x is east, +z is south.
    bool east = nx > 0.38f, west = nx < -0.38f, south = nz > 0.38f, north = nz < -0.38f;
    if (east && south) return "SE";
    if (east && north) return "NE";
    if (west && south) return "SW";
    if (west && north) return "NW";
    if (east) return "E";
    if (west) return "W";
    if (south) return "S";
    return "N";
}

// --------------------------------------------------------------- target query
struct TargetInfo {
    bool valid = false;
    std::string name;
    int health = 0;
    vec3_t pos{};
    float distance = 0.0f;
    float hitBoxY = 1.8f;
    int selfHealth = 20;
    int pops = 0;
    bool totem = false;
};

// Offhand totem probe of another player. Memoized at 500 ms; arm64 only
// (reads the game's own offhand slot through its functions).
struct TotemProbe {
    std::chrono::steady_clock::time_point at = {};
    std::string name;
    bool holds = false;
};
static TotemProbe g_totemProbe;
static bool targetHoldsTotem(const std::string& name) {
#if !defined(__aarch64__)
    return false;
#else
    if (name.empty()) return false;
    auto now = std::chrono::steady_clock::now();
    if (g_totemProbe.name == name && now - g_totemProbe.at < std::chrono::milliseconds(500)) return g_totemProbe.holds;
    bool holds = false;
    Level* level = localPlayer ? localPlayer->getLevel() : nullptr;
    if (level && level->getGameplayUserManager()) {
        Player* found = nullptr;
        level->getGameplayUserManager()->forEachActivePlayer([&](Player& player) {
            if (player.getName() == name) { found = &player; return false; }
            return true;
        }, true);
        uintptr_t base = getAbsoluteAddress(MineLib, 0);
        if (found && base) {
            auto offhandSlot = (void* (*)(void*))(base + 0xc9486c8);  // Actor::getOffhandSlot
            void* stack = offhandSlot(found);
            auto isNull = (bool (*)(void*))(base + 0xd3e3d80);        // ItemStackBase::isNull
            auto isInstance = (bool (*)(void*, void*, bool))(base + 0xd3e11ac);  // ItemStackBase::isInstance
            if (stack && !isNull(stack) && isInstance(stack, (void*)(base + 0x10722418), false)) holds = true;  // VanillaItemNames::TotemOfUndying
        }
    }
    g_totemProbe = {now, name, holds};
    return holds;
#endif
}

inline TargetInfo nearestTarget(float maxRange) {
    TargetInfo info;
    float best = maxRange * maxRange;
    for (PlayerStruct& player : nearPlayerList) {
        if (player.isBot || player.isFriend || player.isProtected) continue;
        if (player.health <= 0 || !player.position) continue;
        float dx = player.position->x - playerPosX;
        float dy = player.position->y - playerPosY;
        float dz = player.position->z - playerPosZ;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 >= best) continue;
        best = d2;
        info.valid = true;
        info.name = player.nickname;
        info.health = player.health;
        info.pos = *player.position;
        info.distance = std::sqrt(d2);
        info.hitBoxY = player.hitBox.y > 0.3f ? player.hitBox.y : 1.8f;
    }
    if (info.valid) {
        info.selfHealth = localPlayer ? localPlayer->getHealth() : 20;
        info.pops = eclient_pop::popsOf(info.name);
        info.totem = targetHoldsTotem(info.name);
    }
    return info;
}

// ---------------------------------------------------------------- text helper
inline void drawPill(ImDrawList* draw_list, float x, float y, const char* text, ImU32 textColor, float padding, float alphaScale) {
    float fontSize = ImGui::GetFontSize();
    ImVec2 textSize = ImGui::CalcTextSize(text);
    ImVec2 rectMin(x, y);
    ImVec2 rectMax(x + textSize.x + padding * 2.0f, y + textSize.y + padding * 2.0f);
    int bgAlpha = (int)(150 * alphaScale);
    draw_list->AddRectFilled(rectMin, rectMax, IM_COL32(8, 6, 12, bgAlpha), 4.0f * scaleGlobal);
    draw_list->AddText(ImVec2(x + padding, y + padding), textColor, text);
}

// ------------------------------------------------------------------ waypoints
struct Waypoint {
    std::string name;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    ImU32 color = IM_COL32(235, 64, 52, 255);
};

static std::vector<Waypoint> g_waypoints;
static bool g_waypointsLoaded = false;
static int g_waypointSeq = 0;
static const ImU32 kWaypointPalette[] = {
    IM_COL32(235, 64, 52, 255), IM_COL32(66, 133, 244, 255), IM_COL32(52, 168, 83, 255),
    IM_COL32(251, 188, 4, 255), IM_COL32(155, 89, 182, 255), IM_COL32(26, 188, 156, 255)
};

inline std::string waypointPath() {
    return std::string("/data/data/") + GameName + "/xal/waypoints.json";
}

inline void loadWaypoints() {
    if (g_waypointsLoaded) return;
    g_waypointsLoaded = true;
    try {
        std::ifstream file(waypointPath());
        if (!file.good()) return;
        json root;
        file >> root;
        if (!root.contains("waypoints") || !root["waypoints"].is_array()) return;
        for (const auto& entry : root["waypoints"]) {
            Waypoint wp;
            wp.name = entry.value("name", std::string("WP"));
            wp.x = entry.value("x", 0.0f);
            wp.y = entry.value("y", 0.0f);
            wp.z = entry.value("z", 0.0f);
            wp.color = static_cast<ImU32>(entry.value("color", 0xFFFFFFFFU));
            g_waypoints.push_back(wp);
        }
        g_waypointSeq = (int)g_waypoints.size();
    } catch (...) {
        g_waypoints.clear();
    }
}

inline void saveWaypoints() {
    try {
        std::error_code dirError;
        std::filesystem::create_directories(std::string("/data/data/") + GameName + "/xal", dirError);
        json root;
        root["waypoints"] = json::array();
        for (const auto& wp : g_waypoints) {
            root["waypoints"].push_back({{"name", wp.name}, {"x", wp.x}, {"y", wp.y}, {"z", wp.z}, {"color", wp.color}});
        }
        std::ofstream file(waypointPath(), std::ios::trunc);
        file << root.dump(2);
    } catch (...) {
    }
}

inline std::vector<Waypoint>& waypoints() {
    loadWaypoints();
    return g_waypoints;
}

inline void addWaypoint() {
    std::vector<Waypoint>& list = waypoints();
    Waypoint wp;
    g_waypointSeq = (int)list.size() + 1;
    wp.name = "WP " + std::to_string(g_waypointSeq);
    wp.x = playerPosX; wp.y = playerPosY; wp.z = playerPosZ;
    wp.color = kWaypointPalette[(g_waypointSeq - 1) % (int)(sizeof(kWaypointPalette) / sizeof(kWaypointPalette[0]))];
    list.push_back(wp);
    saveWaypoints();
}

inline void removeWaypoint(size_t index) {
    std::vector<Waypoint>& list = waypoints();
    if (index >= list.size()) return;
    list.erase(list.begin() + (std::vector<Waypoint>::difference_type)index);
    saveWaypoints();
}

inline void clearWaypoints() {
    std::vector<Waypoint>& list = waypoints();
    list.clear();
    g_waypointSeq = 0;
    saveWaypoints();
}

// -------------------------------------------------------------- esp healthbar
inline ImU32 healthBarColor(float fraction) {
    fraction = std::clamp(fraction, 0.0f, 1.0f);
    int r = (int)(255.0f * (1.0f - fraction));
    int g = (int)(255.0f * fraction);
    return IM_COL32(r, g, 40, 255);
}

inline void drawEspHealthBar(ImDrawList* draw_list, glm::vec2 screenTop, float healthY, int health) {
    float w = 56.0f * scaleGlobal;
    float h = 6.0f * scaleGlobal;
    float x = screenTop.x - w * 0.5f;
    float y = healthY - 12.0f * scaleGlobal;
    float frac = std::clamp(health / 20.0f, 0.0f, 1.0f);
    draw_list->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(0, 0, 0, 170), 2.0f * scaleGlobal);
    if (frac > 0.0f) {
        ImU32 fill = eclientEspHealthGradient ? healthBarColor(frac) : IM_COL32(80, 220, 80, 255);
        draw_list->AddRectFilled(ImVec2(x + 1, y + 1), ImVec2(x + 1 + (w - 2) * frac, y + h - 1), fill, 2.0f * scaleGlobal);
    }
}

inline void gradientTracer(ImDrawList* draw_list, ImVec2 from, ImVec2 to, ImU32 headColor) {
    ImVec4 head = ImGui::ColorConvertU32ToFloat4(headColor);
    const int segments = 16;
    for (int i = 0; i < segments; i++) {
        float t0 = (float)i / (float)segments;
        float t1 = (float)(i + 1) / (float)segments;
        float alpha = 1.0f - t0;
        ImVec2 p0(from.x + (to.x - from.x) * t0, from.y + (to.y - from.y) * t0);
        ImVec2 p1(from.x + (to.x - from.x) * t1, from.y + (to.y - from.y) * t1);
        ImU32 col = IM_COL32((int)(head.x * 255), (int)(head.y * 255), (int)(head.z * 255), (int)(alpha * head.w * 255));
        draw_list->AddLine(p0, p1, col, 2.0f * scaleGlobal);
    }
}

// ------------------------------------------------------------------ main draw
inline void drawHud() {
    if (inMenu || panic) return;
    ImGuiIO& io = ImGui::GetIO();
    pushFrame(io.DeltaTime);
    updateMovement();
    ImDrawList* draw_list = ImGui::GetBackgroundDrawList();
    float s = scaleGlobal;
    float x = 8.0f * s;
    float y = 8.0f * s;
    float pad = 6.0f * s;
    float gap = 6.0f * s;
    ImU32 white = IM_COL32(245, 245, 250, 255);
    ImU32 dim = IM_COL32(190, 188, 205, 255);

    if (eclientWatermark) {
        std::string text = "E-Client";
        if (eclientWmVersion) text += " v4.62";
        if (eclientWmFps) {
            char buf[64];
            snprintf(buf, sizeof(buf), "%d fps", (int)(io.Framerate + 0.5f));
            text += "  |  " + std::string(buf);
        }
        if (eclientWmTps) {
            char buf[64];
            snprintf(buf, sizeof(buf), "%d tps", (int)(ticksPerSecond() + 0.5));
            text += "  |  " + std::string(buf);
        }
        if (eclientWmCoords) {
            char buf[128];
            if (eclientCoordsDecimals) snprintf(buf, sizeof(buf), "%.2f, %.2f, %.2f", playerPosX, playerPosY, playerPosZ);
            else snprintf(buf, sizeof(buf), "%.0f, %.0f, %.0f", playerPosX, playerPosY, playerPosZ);
            text += "  |  " + std::string(buf);
        }
        drawPill(draw_list, x, y, text.c_str(), white, pad, 1.0f);
        y += ImGui::GetFontSize() + pad * 2.0f + gap;
    }

    if (eclientSessionHud) {
        static const std::chrono::steady_clock::time_point kStarted = std::chrono::steady_clock::now();
        long long total = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - kStarted).count();
        long long hours = total / 3600, minutes = (total / 60) % 60, seconds = total % 60;
        char buf[96];
        snprintf(buf, sizeof(buf), "Session %02lld:%02lld:%02lld", hours, minutes, seconds);
        drawPill(draw_list, x, y, buf, dim, pad, 1.0f);
        y += ImGui::GetFontSize() + pad * 2.0f + gap;
    }

    if (eclientInfoPanel) {
        if (eclientInfoBps) {
            char buf[96];
            snprintf(buf, sizeof(buf), "Speed %.1f m/s", g_move.speed);
            drawPill(draw_list, x, y, buf, dim, pad, 1.0f);
            y += ImGui::GetFontSize() + pad * 2.0f + gap;
        }
        if (eclientInfoDirection) {
            char buf[96];
            snprintf(buf, sizeof(buf), "Dir %s", movementDirection());
            drawPill(draw_list, x, y, buf, dim, pad, 1.0f);
            y += ImGui::GetFontSize() + pad * 2.0f + gap;
        }
    }

    if (eclientFpsGraph) {
        const float w = 220.0f * s;
        const float h = 56.0f * s;
        float gx = x;
        float gy = y;
        draw_list->AddRectFilled(ImVec2(gx, gy), ImVec2(gx + w, gy + h), IM_COL32(8, 6, 12, 150), 4.0f * s);
        float samples[120];
        float maxValue = 20.0f;  // never below 20ms full scale
        for (int i = 0; i < 120; i++) {
            samples[i] = g_frameHistory[(g_frameIndex + i) % 120] * 1000.0f;
            if (!std::isfinite(samples[i])) samples[i] = 0.0f;
            if (samples[i] > maxValue) maxValue = samples[i];
        }
        ImVec2 prev;
        for (int i = 0; i < 119; i++) {
            float sx0 = gx + (w * i) / 119.0f;
            float sx1 = gx + (w * (i + 1)) / 119.0f;
            float sy0 = gy + h - (samples[i] / maxValue) * (h - 4.0f * s);
            float sy1 = gy + h - (samples[i + 1] / maxValue) * (h - 4.0f * s);
            if (i == 0) prev = ImVec2(sx0, sy0);
            draw_list->AddLine(prev, ImVec2(sx1, sy1), IM_COL32(179, 0, 255, 230), 1.5f * s);
            prev = ImVec2(sx1, sy1);
        }
        char buf[64];
        snprintf(buf, sizeof(buf), "%.1f ms", samples[119]);
        ImVec2 labelSize = ImGui::CalcTextSize(buf);
        draw_list->AddText(ImVec2(gx + w - labelSize.x - 6.0f * s, gy + 2.0f * s), dim, buf);
        y += h + gap;
    }

    if (eclientTargetHud) {
        TargetInfo target = nearestTarget(64.0f);
        if (target.valid) {
            bool extra = eclientTargetHudCompare || eclientTargetHudTotems;
            float pw = 250.0f * s;
            float ph = (extra ? 104.0f : 78.0f) * s;
            float px = (float)screenWidth - pw - 10.0f * s;
            float py = (float)screenHeight * 0.40f;
            draw_list->AddRectFilled(ImVec2(px, py), ImVec2(px + pw, py + ph), IM_COL32(8, 6, 12, 190), 6.0f * s);
            draw_list->AddRectFilled(ImVec2(px, py), ImVec2(px + 3.0f * s, py + ph), IM_COL32(179, 0, 255, 255), 6.0f * s);
            const char* title = "TARGET";
            draw_list->AddText(ImVec2(px + 12.0f * s, py + 6.0f * s), dim, title);
            draw_list->AddText(ImVec2(px + 12.0f * s, py + 22.0f * s), white, target.name.c_str());
            float bw = pw - 24.0f * s;
            float bh = 8.0f * s;
            float bx = px + 12.0f * s;
            float by = py + 46.0f * s;
            float frac = std::clamp(target.health / 20.0f, 0.0f, 1.0f);
            draw_list->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), IM_COL32(0, 0, 0, 180), 3.0f * s);
            if (frac > 0.0f) draw_list->AddRectFilled(ImVec2(bx + 1, by + 1), ImVec2(bx + 1 + (bw - 2) * frac, by + bh - 1), healthBarColor(frac), 3.0f * s);
            char buf[96];
            snprintf(buf, sizeof(buf), "HP %d   %.1fm", target.health, target.distance);
            ImVec2 size = ImGui::CalcTextSize(buf);
            float rowY = by + bh + 6.0f * s;
            draw_list->AddText(ImVec2(px + pw - size.x - 12.0f * s, rowY), dim, buf);
            if (eclientTargetHudTotems) {
                std::string totemRow;
                if (target.pops > 0) totemRow += "Pops " + std::to_string(target.pops);
                if (target.totem) {
                    if (!totemRow.empty()) totemRow += "   ";
                    totemRow += "Totem";
                }
                if (!totemRow.empty()) draw_list->AddText(ImVec2(px + 12.0f * s, rowY), IM_COL32(251, 188, 4, 255), totemRow.c_str());
            }
            if (eclientTargetHudCompare) {
                const char* verdict = "Even";
                ImVec4 verdictColor(0.65f, 0.65f, 0.72f, 1.0f);
                if (target.selfHealth > target.health) { verdict = "Winning"; verdictColor = ImVec4(0.43f, 0.91f, 0.63f, 1.0f); }
                else if (target.selfHealth < target.health) { verdict = "Losing"; verdictColor = ImVec4(0.96f, 0.38f, 0.50f, 1.0f); }
                char verdictBuf[128];
                snprintf(verdictBuf, sizeof(verdictBuf), "%s  ·  %d vs %d", verdict, target.selfHealth, target.health);
                draw_list->AddText(ImVec2(px + 12.0f * s, py + ph - ImGui::GetFontSize() - 8.0f * s), ImGui::ColorConvertFloat4ToU32(verdictColor), verdictBuf);
            }
        }
    }
}

inline void drawWorldMarks(ImDrawList* draw_list, vec3_t cameraPos, glm::vec2 axisFov, glm::mat4 viewMatrix) {
    glm::vec3 cam(cameraPos.x, cameraPos.y, cameraPos.z);
    glm::vec2 displaySize((float)screenWidth, (float)screenHeight);
    if (eclientTargetHudFollow) {
        TargetInfo target = nearestTarget(64.0f);
        if (target.valid) {
            glm::vec3 above(target.pos.x, target.pos.y + target.hitBoxY + 0.4f, target.pos.z);
            glm::vec2 screen;
            if (OWorldToScreen(cam, above, screen, axisFov, displaySize, viewMatrix)) {
                ImVec2 p(screen.x, screen.y);
                const char* label = "TARGET";
                ImVec2 size = ImGui::CalcTextSize(label);
                draw_list->AddText(ImVec2(p.x - size.x * 0.5f + 1, p.y + 1), IM_COL32(0, 0, 0, 200), label);
                draw_list->AddText(ImVec2(p.x - size.x * 0.5f, p.y), IM_COL32(235, 84, 52, 255), label);
                float r = 5.0f * scaleGlobal;
                draw_list->AddCircleFilled(ImVec2(p.x, p.y - 10.0f * scaleGlobal), r, IM_COL32(235, 64, 52, 220));
                draw_list->AddCircle(ImVec2(p.x, p.y - 10.0f * scaleGlobal), r, IM_COL32(255, 255, 255, 220), 0, 1.5f * scaleGlobal);
            }
        }
    }
    if (eclientWaypoints) {
        std::vector<Waypoint>& list = waypoints();
        for (const auto& wp : list) {
            glm::vec3 point(wp.x, wp.y, wp.z);
            glm::vec2 screen;
            if (!OWorldToScreen(cam, point, screen, axisFov, displaySize, viewMatrix)) continue;
            ImVec2 p(screen.x, screen.y);
            float r = 6.0f * scaleGlobal;
            draw_list->AddCircleFilled(p, r, wp.color);
            draw_list->AddCircle(p, r, IM_COL32(255, 255, 255, 230), 0, 1.5f * scaleGlobal);
            char label[128];
            if (eclientWaypointDistance) {
                float dx = wp.x - playerPosX, dy = wp.y - playerPosY, dz = wp.z - playerPosZ;
                float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
                snprintf(label, sizeof(label), "%s  %.0fm", wp.name.c_str(), dist);
            } else {
                snprintf(label, sizeof(label), "%s", wp.name.c_str());
            }
            ImVec2 size = ImGui::CalcTextSize(label);
            draw_list->AddText(ImVec2(p.x - size.x * 0.5f + 1, p.y + r + 2 * scaleGlobal + 1), IM_COL32(0, 0, 0, 200), label);
            draw_list->AddText(ImVec2(p.x - size.x * 0.5f, p.y + r + 2 * scaleGlobal), IM_COL32(245, 245, 250, 255), label);
        }
    }
}
}
