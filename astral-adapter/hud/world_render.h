#pragma once
// Visual modules ported from the archived Gatyo source (worldesp_gatyo.h,
// Render section of visuals_gatyo.h): Hole ESP, All ESP, Chunk Borders,
// Screen Tint, Custom Text, HUD Image, Pearl Tracker, Log Spot and damage
// numbers. The block scans run on the game tick with a per-tick budget and
// publish plain-data snapshots under a mutex; the overlay copies the snapshot
// and projects the boxes with OWorldToScreen, like the ESP.
//
// The All ESP block table (ids, colors) is from the original HoleESP/AllESP
// port; name matching uses the block type's std::string at offset +8 (the
// last path segment), the same layout the ported combat code reads. Note the
// GameMode/GL hooks (RenderChunk GL path, shader injection) of the original
// in-world renderer are NOT ported; everything here is overlay drawing.
#include <unordered_map>
#include <map>
#include <tuple>
#include <vector>
#include <string>
#include <mutex>
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <chrono>
#include <fstream>

// The toggle globals (astral*) are injected into variables.h by
// prepare-astral-adapter.py so the config save/load can see them; this header
// only carries the implementation and every user of the globals is included
// after variables.h.

GLuint CreateTextureFromMemoryPNG(const unsigned char* png_data, int png_size);  // defined in menu_utils.h (global)

namespace astral_world_render {

inline double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// ---------------------------------------------------------------- 3D drawing
inline bool project(glm::vec3 point, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix, glm::vec2& out) {
    return OWorldToScreen(cam, point, out, axisFov, displaySize, viewMatrix);
}

inline bool projectBox(const glm::vec3& lo, const glm::vec3& hi, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix, glm::vec2 out[8]) {
    const glm::vec3 corners[8] = {
        {lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z},
        {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z},
    };
    for (int i = 0; i < 8; i++) {
        if (!project(corners[i], cam, axisFov, displaySize, viewMatrix, out[i])) return false;
    }
    return true;
}

inline void drawWireBox(ImDrawList* draw_list, const glm::vec3& lo, const glm::vec3& hi, ImU32 color, float thickness, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    glm::vec2 c[8];
    if (!projectBox(lo, hi, cam, axisFov, displaySize, viewMatrix, c)) return;
    static const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& e : edges) draw_list->AddLine(ImVec2(c[e[0]].x, c[e[0]].y), ImVec2(c[e[1]].x, c[e[1]].y), color, thickness);
}

inline void drawFillBox(ImDrawList* draw_list, const glm::vec3& lo, const glm::vec3& hi, ImU32 color, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    glm::vec2 c[8];
    if (!projectBox(lo, hi, cam, axisFov, displaySize, viewMatrix, c)) return;
    static const int faces[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
    for (const auto& f : faces) {
        const ImVec2 points[4] = {ImVec2(c[f[0]].x, c[f[0]].y), ImVec2(c[f[1]].x, c[f[1]].y), ImVec2(c[f[2]].x, c[f[2]].y), ImVec2(c[f[3]].x, c[f[3]].y)};
        draw_list->AddConvexPolyFilled(points, 4, color);
    }
}

inline void drawWorldLine(ImDrawList* draw_list, const glm::vec3& a, const glm::vec3& b, ImU32 color, float thickness, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    glm::vec2 sa, sb;
    if (!project(a, cam, axisFov, displaySize, viewMatrix, sa)) return;
    if (!project(b, cam, axisFov, displaySize, viewMatrix, sb)) return;
    draw_list->AddLine(ImVec2(sa.x, sa.y), ImVec2(sb.x, sb.y), color, thickness);
}

inline void drawWorldText(ImDrawList* draw_list, const glm::vec3& point, const char* text, ImU32 color, float fontSize, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    glm::vec2 s;
    if (!project(point, cam, axisFov, displaySize, viewMatrix, s)) return;
    ImVec2 size = ImGui::CalcTextSize(text);
    float k = fontSize / ImGui::GetFontSize();
    ImVec2 base(s.x - size.x * k * 0.5f, s.y);
    draw_list->AddText(nullptr, fontSize, ImVec2(base.x + 1.5f, base.y + 1.5f), IM_COL32(0, 0, 0, 180), text);
    draw_list->AddText(nullptr, fontSize, base, color, text);
}


constexpr float kAccentR = 0.70f, kAccentG = 0.00f, kAccentB = 1.00f;  // Astral brand violet (matches the panel accent)

inline ImVec4 accentColor(float alpha) { return ImVec4(kAccentR, kAccentG, kAccentB, alpha); }

inline ImU32 colorWithAlpha(const float* rgb, float alpha) {
    return IM_COL32((int)std::clamp(rgb[0] * 255.0f, 0.0f, 255.0f), (int)std::clamp(rgb[1] * 255.0f, 0.0f, 255.0f), (int)std::clamp(rgb[2] * 255.0f, 0.0f, 255.0f), (int)std::clamp(alpha * 255.0f, 0.0f, 255.0f));
}

// Block id ("tile.chest" / "minecraft:chest" -> "chest"), lowercased.
inline std::string blockId(Block* block) {
    if (!block) return {};
    BlockType* type = block->getBlockTypeClassCustom();
    if (!type) return {};
    const std::string& full = *(const std::string*)((char*)type + 8);
    size_t cut = full.find_last_of(".:");
    std::string id = full.substr(cut == std::string::npos ? 0 : cut + 1);
    for (char& c : id) c = (char)tolower((unsigned char)c);
    return id;
}

static std::mutex g_worldMutex;

struct HoleEntry { int x, y, z; uint8_t type, shape; };
enum HoleKind : uint8_t { kKindOther, kKindAir, kKindObsidian, kKindBedrock };
enum HoleType : uint8_t { kHoleInvalid, kHoleBedrock, kHoleObsidian, kHoleMixed };
struct WorldEntity { uintptr_t id; int typeId; vec3_t position; vec2_t hitBox; };
struct EspBox { float loX, loY, loZ, hiX, hiY, hiZ; ImU32 color; };
struct PearlTrail { uintptr_t id; std::vector<vec3_t> points; std::vector<vec3_t> predicted; bool hasLanding = false; vec3_t landing{}; std::string owner; bool alive = true; int deadTicks = 0; };
struct LogSpot { std::string name; vec3_t feet{}; vec2_t hitBox{}; double time = 0.0; };
struct Snapshot {
    std::vector<HoleEntry> holes;
    std::vector<EspBox> blocks;
    std::vector<EspBox> entities;
    std::vector<PearlTrail> pearls;
    std::vector<LogSpot> logSpots;
    int found = 0;
};
static Snapshot g_shared;
static vec3_t g_lastFeet{};
static bool g_hasLastFeet = false;

// ---------------------------------------------------------------- Hole ESP
static std::unordered_map<BlockType*, uint8_t> g_holeKinds;
static std::map<std::tuple<int, int, int>, HoleEntry> g_holes;
static int g_holeCursorX = 0, g_holeCursorY = 0, g_holeCursorZ = 0;

inline uint8_t holeKindAt(BlockSource* region, int x, int y, int z) {
    Block* block = region ? region->getBlock(vec3_ti{x, y, z}) : nullptr;
    if (!block || block->isAir()) return kKindAir;
    BlockType* type = block->getBlockTypeClassCustom();
    if (!type) return kKindOther;
    auto it = g_holeKinds.find(type);
    if (it != g_holeKinds.end()) return it->second;
    std::string id = blockId(block);
    uint8_t kind = id == "bedrock" ? kKindBedrock : (id == "obsidian" ? kKindObsidian : kKindOther);
    g_holeKinds.emplace(type, kind);
    return kind;
}

inline bool holeOpen(BlockSource* region, int x, int y, int z) {
    return holeKindAt(region, x, y, z) == kKindAir && holeKindAt(region, x, y + 1, z) == kKindAir;
}

struct HoleWalls {
    BlockSource* region;
    int bedrock, obsidian;
    bool at(int x, int y, int z) {
        uint8_t kind = holeKindAt(region, x, y, z);
        bedrock += kind == kKindBedrock;
        obsidian += kind == kKindObsidian;
        return kind == kKindBedrock || kind == kKindObsidian;
    }
};

// A 2x1 is recognised from its -X or -Z anchor block.
inline uint8_t holeTypeAt(BlockSource* region, int x, int y, int z, uint8_t* shape) {
    if (!holeOpen(region, x, y, z)) return kHoleInvalid;
    HoleWalls w{region, 0, 0};
    if (!w.at(x, y - 1, z) || !w.at(x - 1, y, z) || !w.at(x, y, z - 1)) return kHoleInvalid;
    bool wallX = w.at(x + 1, y, z), wallZ = w.at(x, y, z + 1);
    if (wallX && wallZ) { *shape = 0; }
    else if (!wallX && wallZ) {
        if (!holeOpen(region, x + 1, y, z) || !w.at(x + 1, y - 1, z) || !w.at(x + 2, y, z) || !w.at(x + 1, y, z - 1) || !w.at(x + 1, y, z + 1)) return kHoleInvalid;
        *shape = 1;
    } else if (wallX && !wallZ) {
        if (!holeOpen(region, x, y, z + 1) || !w.at(x, y - 1, z + 1) || !w.at(x, y, z + 2) || !w.at(x - 1, y, z + 1) || !w.at(x + 1, y, z + 1)) return kHoleInvalid;
        *shape = 2;
    } else return kHoleInvalid;
    if (w.bedrock > 0 && w.obsidian == 0) return kHoleBedrock;
    if (w.obsidian > 0 && w.bedrock == 0) return kHoleObsidian;
    return kHoleMixed;
}

inline void holeEspTick(BlockSource* region, const vec3_t& feet, std::vector<HoleEntry>& out) {
    int cx = (int)floorf(feet.x), cy = (int)floorf(feet.y + 0.5f), cz = (int)floorf(feet.z);
    int hr = astralHoleEspRadiusH, vr = astralHoleEspRadiusV;
    if (abs(g_holeCursorX) > hr || abs(g_holeCursorZ) > hr || abs(g_holeCursorY) > vr) {
        g_holeCursorX = g_holeCursorZ = -hr;
        g_holeCursorY = -vr;
    }
    int total = (2 * hr + 1) * (2 * hr + 1) * (2 * vr + 1);
    for (int i = 0, budget = std::min(1024, total); i < budget; i++) {
        int x = cx + g_holeCursorX, y = cy + g_holeCursorY, z = cz + g_holeCursorZ;
        uint8_t shape = 0;
        uint8_t type = holeTypeAt(region, x, y, z, &shape);
        auto key = std::make_tuple(x, y, z);
        if (type != kHoleInvalid) g_holes[key] = {x, y, z, type, shape};
        else g_holes.erase(key);
        if (++g_holeCursorX > hr) {
            g_holeCursorX = -hr;
            if (++g_holeCursorZ > hr) {
                g_holeCursorZ = -hr;
                if (++g_holeCursorY > vr) g_holeCursorY = -vr;
            }
        }
    }
    float maxDistance = (float)astralHoleEspDistance;
    for (auto it = g_holes.begin(); it != g_holes.end();) {
        const HoleEntry& h = it->second;
        if (abs(h.x - cx) > hr + 1 || abs(h.z - cz) > hr + 1 || abs(h.y - cy) > vr + 1) {
            it = g_holes.erase(it);
            continue;
        }
        float dx = h.x + 0.5f - feet.x, dy = (float)h.y - feet.y, dz = h.z + 0.5f - feet.z;
        if (dx * dx + dy * dy + dz * dz <= maxDistance * maxDistance) out.push_back(h);
        ++it;
    }
}

inline void holeEspReset() {
    g_holes.clear();
    g_holeKinds.clear();
    g_holeCursorX = g_holeCursorY = g_holeCursorZ = 0;
}

enum AllEspCategory : uint8_t { AE_STORAGE, AE_UTILITY, AE_SPAWNER, AE_PORTAL, AE_ORE, AE_VALUABLE, AE_NETHER, AE_REDSTONE, AE_LIGHT, AE_NATURE, AE_WORLD, AE_CATEGORIES };
static const char* kAllEspCategoryNames[AE_CATEGORIES] = {
	"Storage", "Utility", "Spawners", "Portals", "Ores", "Valuables", "Nether", "Redstone", "Light", "Nature", "World"
};
struct AllEspRule {
	const char* id;
	uint8_t category;
	const char* label;
	const char* match;
	ImU32 color;
};
// Block table ported from the archived original (ids, categories, colors).
static const AllEspRule kAllEspRules[] = {
	{"chest", AE_STORAGE, "Chest", "chest", IM_COL32(255, 165, 0, 255)},
	{"trapped_chest", AE_STORAGE, "Trapped chest", "trapped_chest", IM_COL32(255, 100, 0, 255)},
	{"ender_chest", AE_STORAGE, "Ender chest", "ender_chest", IM_COL32(200, 0, 200, 255)},
	{"shulker_box", AE_STORAGE, "Shulker boxes", "~shulker_box", IM_COL32(170, 60, 200, 255)},
	{"barrel", AE_STORAGE, "Barrel", "barrel", IM_COL32(155, 75, 0, 255)},
	{"hopper", AE_STORAGE, "Hopper", "hopper", IM_COL32(128, 128, 128, 255)},
	{"furnace", AE_UTILITY, "Furnace", "furnace|lit_furnace", IM_COL32(110, 110, 110, 255)},
	{"blast_furnace", AE_UTILITY, "Blast furnace", "blast_furnace|lit_blast_furnace", IM_COL32(100, 100, 120, 255)},
	{"smoker", AE_UTILITY, "Smoker", "smoker|lit_smoker", IM_COL32(120, 100, 90, 255)},
	{"brewing_stand", AE_UTILITY, "Brewing stand", "brewing_stand", IM_COL32(255, 200, 0, 255)},
	{"enchanting_table", AE_UTILITY, "Enchanting table", "enchanting_table", IM_COL32(130, 40, 220, 255)},
	{"crafting_table", AE_UTILITY, "Crafting table", "crafting_table", IM_COL32(170, 110, 60, 255)},
	{"anvil", AE_UTILITY, "Anvil", "~anvil", IM_COL32(120, 120, 120, 255)},
	{"beacon", AE_UTILITY, "Beacon", "beacon", IM_COL32(0, 255, 255, 255)},
	{"bed", AE_UTILITY, "Bed", "bed", IM_COL32(255, 50, 50, 255)},
	{"bell", AE_UTILITY, "Bell", "bell", IM_COL32(255, 215, 0, 255)},
	{"lectern", AE_UTILITY, "Lectern", "lectern", IM_COL32(170, 120, 60, 255)},
	{"jukebox", AE_UTILITY, "Jukebox", "jukebox", IM_COL32(170, 90, 40, 255)},
	{"sign", AE_UTILITY, "Signs", "~sign", IM_COL32(190, 140, 80, 255)},
	{"campfire", AE_UTILITY, "Campfires", "campfire|soul_campfire", IM_COL32(255, 140, 0, 255)},
	{"cauldron", AE_UTILITY, "Cauldron", "~cauldron", IM_COL32(110, 110, 110, 255)},
	{"grindstone", AE_UTILITY, "Grindstone", "grindstone", IM_COL32(150, 150, 150, 255)},
	{"stonecutter", AE_UTILITY, "Stonecutter", "stonecutter_block|stonecutter", IM_COL32(160, 160, 160, 255)},
	{"smithing_table", AE_UTILITY, "Smithing table", "smithing_table", IM_COL32(90, 90, 110, 255)},
	{"loom", AE_UTILITY, "Loom", "loom", IM_COL32(180, 150, 100, 255)},
	{"cartography_table", AE_UTILITY, "Cartography table", "cartography_table", IM_COL32(160, 120, 70, 255)},
	{"fletching_table", AE_UTILITY, "Fletching table", "fletching_table", IM_COL32(180, 150, 90, 255)},
	{"conduit", AE_UTILITY, "Conduit", "conduit", IM_COL32(0, 200, 200, 255)},
	{"cake", AE_UTILITY, "Cake", "cake", IM_COL32(255, 200, 200, 255)},
	{"command_block", AE_UTILITY, "Command blocks", "~command_block", IM_COL32(255, 100, 0, 255)},
	{"structure_block", AE_UTILITY, "Structure block", "structure_block", IM_COL32(170, 60, 170, 255)},
	{"mob_spawner", AE_SPAWNER, "Monster spawner", "mob_spawner", IM_COL32(80, 80, 255, 255)},
	{"trial_spawner", AE_SPAWNER, "Trial spawner", "trial_spawner", IM_COL32(200, 100, 0, 255)},
	{"vault", AE_SPAWNER, "Vault", "vault", IM_COL32(200, 110, 30, 255)},
	{"obsidian", AE_PORTAL, "Obsidian", "obsidian", IM_COL32(110, 50, 190, 255)},
	{"crying_obsidian", AE_PORTAL, "Crying obsidian", "crying_obsidian", IM_COL32(150, 60, 230, 255)},
	{"respawn_anchor", AE_PORTAL, "Respawn anchor", "respawn_anchor", IM_COL32(130, 30, 190, 255)},
	{"portal", AE_PORTAL, "Nether portal", "portal", IM_COL32(140, 40, 255, 255)},
	{"end_portal_frame", AE_PORTAL, "End portal frame", "end_portal_frame", IM_COL32(40, 160, 140, 255)},
	{"end_portal", AE_PORTAL, "End portal", "end_portal", IM_COL32(30, 120, 120, 255)},
	{"end_gateway", AE_PORTAL, "End gateway", "end_gateway", IM_COL32(110, 50, 160, 255)},
	{"lodestone", AE_PORTAL, "Lodestone", "lodestone", IM_COL32(170, 170, 170, 255)},
	{"diamond_ore", AE_ORE, "Diamond", "diamond_ore|deepslate_diamond_ore", IM_COL32(0, 255, 255, 255)},
	{"emerald_ore", AE_ORE, "Emerald", "emerald_ore|deepslate_emerald_ore", IM_COL32(0, 255, 0, 255)},
	{"gold_ore", AE_ORE, "Gold", "gold_ore|deepslate_gold_ore", IM_COL32(255, 215, 0, 255)},
	{"iron_ore", AE_ORE, "Iron", "iron_ore|deepslate_iron_ore", IM_COL32(210, 180, 140, 255)},
	{"lapis_ore", AE_ORE, "Lapis", "lapis_ore|deepslate_lapis_ore", IM_COL32(40, 70, 255, 255)},
	{"redstone_ore", AE_ORE, "Redstone", "~redstone_ore", IM_COL32(255, 0, 0, 255)},
	{"coal_ore", AE_ORE, "Coal", "coal_ore|deepslate_coal_ore", IM_COL32(90, 90, 90, 255)},
	{"copper_ore", AE_ORE, "Copper", "copper_ore|deepslate_copper_ore", IM_COL32(184, 115, 51, 255)},
	{"amethyst", AE_ORE, "Amethyst", "amethyst_cluster|~amethyst_bud", IM_COL32(170, 0, 255, 255)},
	{"budding_amethyst", AE_ORE, "Budding amethyst", "budding_amethyst", IM_COL32(190, 70, 255, 255)},
	{"diamond_block", AE_VALUABLE, "Diamond block", "diamond_block", IM_COL32(0, 255, 255, 255)},
	{"emerald_block", AE_VALUABLE, "Emerald block", "emerald_block", IM_COL32(0, 255, 0, 255)},
	{"gold_block", AE_VALUABLE, "Gold block", "gold_block", IM_COL32(255, 215, 0, 255)},
	{"iron_block", AE_VALUABLE, "Iron block", "iron_block", IM_COL32(220, 220, 220, 255)},
	{"netherite_block", AE_VALUABLE, "Netherite block", "netherite_block", IM_COL32(110, 90, 90, 255)},
	{"lapis_block", AE_VALUABLE, "Lapis block", "lapis_block", IM_COL32(40, 70, 255, 255)},
	{"ancient_debris", AE_NETHER, "Ancient debris", "ancient_debris", IM_COL32(170, 90, 40, 255)},
	{"nether_gold_ore", AE_NETHER, "Nether gold ore", "nether_gold_ore", IM_COL32(255, 200, 0, 255)},
	{"quartz_ore", AE_NETHER, "Quartz ore", "quartz_ore", IM_COL32(230, 230, 230, 255)},
	{"gilded_blackstone", AE_NETHER, "Gilded blackstone", "gilded_blackstone", IM_COL32(200, 170, 50, 255)},
	{"magma", AE_NETHER, "Magma block", "magma", IM_COL32(220, 90, 0, 255)},
	{"soul_sand", AE_NETHER, "Soul sand", "soul_sand", IM_COL32(130, 100, 70, 255)},
	{"nether_wart", AE_NETHER, "Nether wart", "nether_wart", IM_COL32(180, 20, 20, 255)},
	{"tnt", AE_REDSTONE, "TNT", "tnt", IM_COL32(255, 0, 0, 255)},
	{"dispenser", AE_REDSTONE, "Dispenser", "dispenser", IM_COL32(130, 130, 130, 255)},
	{"dropper", AE_REDSTONE, "Dropper", "dropper", IM_COL32(120, 120, 120, 255)},
	{"observer", AE_REDSTONE, "Observer", "observer", IM_COL32(130, 130, 130, 255)},
	{"piston", AE_REDSTONE, "Pistons", "piston|sticky_piston", IM_COL32(160, 160, 70, 255)},
	{"redstone_block", AE_REDSTONE, "Redstone block", "redstone_block", IM_COL32(220, 0, 0, 255)},
	{"redstone_wire", AE_REDSTONE, "Redstone dust", "redstone_wire", IM_COL32(200, 0, 0, 255)},
	{"redstone_torch", AE_REDSTONE, "Redstone torch", "redstone_torch|unlit_redstone_torch", IM_COL32(200, 30, 30, 255)},
	{"repeater", AE_REDSTONE, "Repeater", "unpowered_repeater|powered_repeater", IM_COL32(190, 40, 40, 255)},
	{"comparator", AE_REDSTONE, "Comparator", "unpowered_comparator|powered_comparator", IM_COL32(180, 50, 50, 255)},
	{"redstone_lamp", AE_REDSTONE, "Redstone lamp", "redstone_lamp|lit_redstone_lamp", IM_COL32(220, 160, 0, 255)},
	{"lever", AE_REDSTONE, "Lever", "lever", IM_COL32(150, 130, 100, 255)},
	{"button", AE_REDSTONE, "Buttons", "~button", IM_COL32(160, 160, 160, 255)},
	{"pressure_plate", AE_REDSTONE, "Pressure plates", "~pressure_plate", IM_COL32(150, 150, 150, 255)},
	{"target", AE_REDSTONE, "Target", "target", IM_COL32(220, 60, 60, 255)},
	{"daylight_detector", AE_REDSTONE, "Daylight detector", "daylight_detector|daylight_detector_inverted", IM_COL32(210, 190, 110, 255)},
	{"noteblock", AE_REDSTONE, "Note block", "noteblock", IM_COL32(170, 90, 40, 255)},
	{"tripwire_hook", AE_REDSTONE, "Tripwire hook", "tripwire_hook", IM_COL32(170, 170, 170, 255)},
	{"sculk_sensor", AE_REDSTONE, "Sculk sensors", "sculk_sensor|calibrated_sculk_sensor", IM_COL32(0, 140, 170, 255)},
	{"sculk_shrieker", AE_REDSTONE, "Sculk shrieker", "sculk_shrieker", IM_COL32(0, 160, 190, 255)},
	{"sculk_catalyst", AE_REDSTONE, "Sculk catalyst", "sculk_catalyst", IM_COL32(0, 120, 150, 255)},
	{"glowstone", AE_LIGHT, "Glowstone", "glowstone", IM_COL32(255, 255, 100, 255)},
	{"sea_lantern", AE_LIGHT, "Sea lantern", "sea_lantern", IM_COL32(150, 220, 255, 255)},
	{"shroomlight", AE_LIGHT, "Shroomlight", "shroomlight", IM_COL32(255, 180, 50, 255)},
	{"froglight", AE_LIGHT, "Froglights", "~froglight", IM_COL32(200, 255, 150, 255)},
	{"end_rod", AE_LIGHT, "End rod", "end_rod", IM_COL32(255, 255, 200, 255)},
	{"torch", AE_LIGHT, "Torches", "torch|soul_torch|copper_torch", IM_COL32(255, 200, 50, 255)},
	{"lantern", AE_LIGHT, "Lanterns", "lantern|soul_lantern", IM_COL32(255, 180, 50, 255)},
	{"candle", AE_LIGHT, "Candles", "~candle", IM_COL32(255, 220, 150, 255)},
	{"jack_o_lantern", AE_LIGHT, "Jack o'lantern", "lit_pumpkin", IM_COL32(255, 160, 0, 255)},
	{"bee_nest", AE_NATURE, "Bee nests and hives", "bee_nest|beehive", IM_COL32(255, 200, 50, 255)},
	{"cactus", AE_NATURE, "Cactus", "cactus", IM_COL32(0, 170, 0, 255)},
	{"sugar_cane", AE_NATURE, "Sugar cane", "reeds|sugar_cane", IM_COL32(100, 200, 50, 255)},
	{"bamboo", AE_NATURE, "Bamboo", "bamboo", IM_COL32(80, 180, 50, 255)},
	{"chorus", AE_NATURE, "Chorus", "chorus_flower|chorus_plant", IM_COL32(200, 100, 255, 255)},
	{"sweet_berry", AE_NATURE, "Sweet berry bush", "sweet_berry_bush", IM_COL32(220, 50, 50, 255)},
	{"moss_block", AE_NATURE, "Moss block", "moss_block", IM_COL32(70, 170, 70, 255)},
	{"dripstone", AE_NATURE, "Dripstone", "dripstone_block|pointed_dripstone", IM_COL32(170, 140, 100, 255)},
	{"sponge", AE_NATURE, "Sponges", "sponge|wet_sponge", IM_COL32(255, 255, 0, 255)},
	{"water", AE_WORLD, "Water", "water|flowing_water", IM_COL32(0, 110, 255, 255)},
	{"lava", AE_WORLD, "Lava", "lava|flowing_lava", IM_COL32(255, 90, 0, 255)},
};
static const int kAllEspRuleCount = (int)(sizeof(kAllEspRules) / sizeof(kAllEspRules[0]));

// ---------------------------------------------------------------- All ESP
struct AllEspMatcher {
    std::string pattern;
    bool contains;
    ImU32 color;
};
struct AllEspBlock {
    int x, y, z;
    ImU32 color;
};
static std::vector<AllEspMatcher> g_allEspMatchers;
static std::unordered_map<BlockType*, ImU32> g_allEspTypeColor;  // 0 = not marked
static std::map<std::tuple<int, int, int>, AllEspBlock> g_allEspBlocks;
static uint64_t g_allEspFilterHash = 0;
static vec3_ti g_allEspCenter{};
static bool g_allEspCenterValid = false;
static int g_allEspCursorX = 0, g_allEspCursorY = 0, g_allEspCursorZ = 0;

inline std::string allEspNormalize(const char* begin, const char* end) {
    std::string out;
    for (const char* p = begin; p < end; p++) {
        if (*p != '_') out.push_back((char)tolower((unsigned char)*p));
    }
    return out;
}

inline uint64_t allEspHash(uint64_t h, const std::string& s) {
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ull;
    }
    return (h ^ 0xFF) * 1099511628211ull;
}

inline uint32_t allEspTokenColor(const std::string& token) {
    uint32_t h = 2166136261u;
    for (unsigned char c : token) {
        h ^= c;
        h *= 16777619u;
    }
    return IM_COL32(80 + (h & 0x7F), 80 + ((h >> 8) & 0x7F), 80 + ((h >> 16) & 0x7F), 255);
}

inline std::vector<std::string> allEspParseList(const std::string& src) {
    std::vector<std::string> out;
    std::string cur;
    auto flush = [&]() {
        while (!cur.empty() && cur.back() == '_') cur.pop_back();
        if (!cur.empty()) out.push_back(cur);
        cur.clear();
    };
    for (char raw : src) {
        if (raw == ',' || raw == ';' || raw == '\n') {
            flush();
            continue;
        }
        char c = (char)tolower((unsigned char)raw);
        if (c == ' ' || c == '\t') {
            if (cur.empty()) continue;
            c = '_';
        }
        if (c == '_' && cur.empty()) continue;
        cur.push_back(c);
    }
    flush();
    return out;
}

inline void allEspUpdateFilter() {
    uint64_t hash = 1099511628211ull;
    for (const std::string& id : astralAllEspSelected) hash = allEspHash(hash, id);
    hash = allEspHash(hash, astralAllEspCustom);
    if (hash == g_allEspFilterHash) return;
    g_allEspFilterHash = hash;
    g_allEspMatchers.clear();
    for (const AllEspRule& rule : kAllEspRules) {
        if (std::find(astralAllEspSelected.begin(), astralAllEspSelected.end(), rule.id) == astralAllEspSelected.end()) continue;
        const char* p = rule.match;
        while (*p) {
            const char* end = strchr(p, '|');
            if (!end) end = p + strlen(p);
            bool contains = *p == '~';
            std::string pattern = allEspNormalize(p + (contains ? 1 : 0), end);
            if (!pattern.empty()) g_allEspMatchers.push_back({pattern, contains, rule.color});
            p = *end ? end + 1 : end;
        }
    }
    for (const std::string& token : allEspParseList(astralAllEspCustom)) {
        std::string pattern = allEspNormalize(token.data(), token.data() + token.size());
        if (!pattern.empty()) g_allEspMatchers.push_back({pattern, true, allEspTokenColor(token)});
    }
    g_allEspTypeColor.clear();
    g_allEspBlocks.clear();
    g_allEspCenterValid = false;
    g_allEspCursorX = g_allEspCursorY = g_allEspCursorZ = 0;
}

inline ImU32 allEspColorOf(Block* block) {
    BlockType* type = block->getBlockTypeClassCustom();
    if (!type) return 0;
    auto cached = g_allEspTypeColor.find(type);
    if (cached != g_allEspTypeColor.end()) return cached->second;
    const std::string& full = *(const std::string*)((char*)type + 8);
    size_t cut = full.find_last_of(".:");
    std::string name = allEspNormalize(full.c_str() + (cut == std::string::npos ? 0 : cut + 1), full.c_str() + full.size());
    ImU32 color = 0;
    for (const AllEspMatcher& m : g_allEspMatchers) {
        if (m.contains ? name.find(m.pattern) != std::string::npos : m.pattern == name) {
            color = m.color;
            break;
        }
    }
    g_allEspTypeColor.emplace(type, color);
    return color;
}

inline void allEspScanBlocks(BlockSource* region, const vec3_t& eyes, std::vector<EspBox>& out) {
    int r = astralAllEspRadius, yr = astralAllEspYRange;
    vec3_ti center = {(int)floorf(eyes.x), (int)floorf(eyes.y + 0.5f), (int)floorf(eyes.z)};
    if (!g_allEspCenterValid || abs(center.x - g_allEspCenter.x) > std::max(16, r / 4) || abs(center.z - g_allEspCenter.z) > std::max(16, r / 4) ||
        abs(center.y - g_allEspCenter.y) > std::max(8, yr / 8) || abs(g_allEspCursorX) > r || abs(g_allEspCursorZ) > r || abs(g_allEspCursorY) > yr) {
        g_allEspCenter = center;
        g_allEspCenterValid = true;
        g_allEspBlocks.clear();
        g_allEspCursorX = g_allEspCursorY = g_allEspCursorZ = 0;
    }
    if (!g_allEspMatchers.empty()) {
        for (int i = 0; i < astralAllEspBudget; i++) {
            int x = g_allEspCenter.x + g_allEspCursorX, y = g_allEspCenter.y + g_allEspCursorY, z = g_allEspCenter.z + g_allEspCursorZ;
            if (y >= -64 && y < 320) {
                Block* block = region ? region->getBlock(vec3_ti{x, y, z}) : nullptr;
                ImU32 color = !block || block->isAir() ? 0 : allEspColorOf(block);
                auto key = std::make_tuple(x, y, z);
                if (color) g_allEspBlocks[key] = {x, y, z, color};
                else if (!g_allEspBlocks.empty()) g_allEspBlocks.erase(key);
            }
            if (++g_allEspCursorX > r) {
                g_allEspCursorX = -r;
                if (++g_allEspCursorZ > r) {
                    g_allEspCursorZ = -r;
                    if (++g_allEspCursorY > yr) g_allEspCursorY = -yr;
                }
            }
        }
    }
    struct Candidate {
        float distance;
        const AllEspBlock* block;
    };
    std::vector<Candidate> candidates;
    candidates.reserve(g_allEspBlocks.size());
    for (auto it = g_allEspBlocks.begin(); it != g_allEspBlocks.end();) {
        const AllEspBlock& b = it->second;
        if (abs(b.x - center.x) > r || abs(b.z - center.z) > r || abs(b.y - center.y) > yr) {
            it = g_allEspBlocks.erase(it);
            continue;
        }
        float dx = b.x + 0.5f - eyes.x, dy = b.y + 0.5f - eyes.y, dz = b.z + 0.5f - eyes.z;
        candidates.push_back({dx * dx + dy * dy + dz * dz, &b});
        ++it;
    }
    size_t keep = std::min(candidates.size(), (size_t)astralAllEspMaxBoxes);
    auto closer = [](const Candidate& a, const Candidate& b) { return a.distance < b.distance; };
    if (keep < candidates.size()) std::nth_element(candidates.begin(), candidates.begin() + keep, candidates.end(), closer);
    for (size_t i = 0; i < keep; i++) {
        const AllEspBlock& b = *candidates[i].block;
        EspBox box;
        box.loX = (float)b.x;
        box.loY = (float)b.y;
        box.loZ = (float)b.z;
        box.hiX = box.loX + 1.0f;
        box.hiY = box.loY + 1.0f;
        box.hiZ = box.loZ + 1.0f;
        box.color = b.color;
        out.push_back(box);
    }
}

inline ImU32 allEspEntityColor(int type) {
    if (type == 319) return astralAllEspPlayers ? IM_COL32(255, 50, 50, 255) : 0;
    if (type & 0x100) return astralAllEspMobs ? IM_COL32(100, 200, 255, 255) : 0;
    switch (type & 0xFF) {
        case 64: return astralAllEspItems ? IM_COL32(255, 255, 100, 255) : 0;
        case 69: return astralAllEspXp ? IM_COL32(100, 255, 100, 255) : 0;
        case 71: return astralAllEspCrystals ? IM_COL32(255, 0, 255, 255) : 0;
        case 65: return astralAllEspTnt ? IM_COL32(255, 0, 0, 255) : 0;
        case 90: case 218: return astralAllEspBoats ? IM_COL32(170, 110, 60, 255) : 0;
        case 84: case 96: case 97: case 98: case 100: return astralAllEspMinecarts ? IM_COL32(170, 170, 170, 255) : 0;
    }
    return 0;
}

// EntityStruct position for players is eye level (1.62 above feet); for the
// rest it is the feet position, like the ESP actor loop.
inline void allEspCollectEntities(const std::vector<WorldEntity>& entities, const vec3_t& eyes, std::vector<EspBox>& out) {
    float maxDistance = (float)astralAllEspRadius * 1.5f;
    for (const WorldEntity& e : entities) {
        ImU32 color = allEspEntityColor(e.typeId);
        if (!color) continue;
        float dx = e.position.x - eyes.x, dy = e.position.y - eyes.y, dz = e.position.z - eyes.z;
        if (dx * dx + dy * dy + dz * dz > maxDistance * maxDistance) continue;
        float width = std::max(e.hitBox.x, 0.2f), height = std::max(e.hitBox.y, 0.2f);
        float feetY = e.typeId == 319 ? e.position.y - 1.62f : e.position.y;
        EspBox box;
        box.loX = e.position.x - width * 0.5f;
        box.loY = feetY;
        box.loZ = e.position.z - width * 0.5f;
        box.hiX = box.loX + width;
        box.hiY = box.loY + height;
        box.hiZ = box.loZ + width;
        box.color = color;
        out.push_back(box);
    }
}

static void allEspReset() {
    g_allEspMatchers.clear();
    g_allEspTypeColor.clear();
    g_allEspBlocks.clear();
    g_allEspFilterHash = 0;
    g_allEspCenterValid = false;
    g_allEspCursorX = g_allEspCursorY = g_allEspCursorZ = 0;
}


// ---------------------------------------------------------------- Pearls
static const int kTypeEnderPearl = 0x400057;  // Gatyo: 87 | projectile flag 0x400000

static std::vector<PearlTrail> g_pearls;

static float pearlDistance3(const vec3_t& a, const vec3_t& b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

// Simulates the flight from the last velocity (gravity 0.03 and friction
// 0.99 per tick, like throwable projectiles) until it hits a block.
inline void predictPearl(PearlTrail& trail, BlockSource* region) {
    trail.predicted.clear();
    trail.hasLanding = false;
    if (!region || trail.points.size() < 2) return;
    vec3_t pos = trail.points.back();
    const vec3_t& prev = trail.points[trail.points.size() - 2];
    vec3_t vel = {pos.x - prev.x, pos.y - prev.y, pos.z - prev.z};
    if (fabsf(vel.x) + fabsf(vel.y) + fabsf(vel.z) < 0.01f) return;
    trail.predicted.push_back(pos);
    for (int tick = 0; tick < 300; tick++) {
        vec3_t next = {pos.x + vel.x, pos.y + vel.y, pos.z + vel.z};
        float length = pearlDistance3(pos, next);
        int steps = (int)std::clamp(ceilf(length / 0.5f), 1.0f, 16.0f);
        for (int i = 1; i <= steps; i++) {
            float t = (float)i / steps;
            vec3_t sample = {pos.x + (next.x - pos.x) * t, pos.y + (next.y - pos.y) * t, pos.z + (next.z - pos.z) * t};
            vec3_ti block = {(int)floorf(sample.x), (int)floorf(sample.y), (int)floorf(sample.z)};
            Block* hit = region->getBlock(block);
            if (hit && !hit->isAir()) {
                trail.predicted.push_back(sample);
                trail.landing = sample;
                trail.hasLanding = true;
                return;
            }
        }
        pos = next;
        vel.x *= 0.99f;
        vel.y = vel.y * 0.99f - 0.03f;
        vel.z *= 0.99f;
        if (tick % 2 == 1) trail.predicted.push_back(pos);
        if (pos.y < -80.0f) return;
    }
}

static const float kLogSpotMaxDistance = 48.0f;
struct LogSeen {
    vec3_t feet;
    vec2_t hitBox;
    int health;
    float distance;
};
static std::unordered_map<std::string, LogSeen> g_logPrev;
static std::vector<LogSpot> g_logSpots;

inline void updatePearls(const std::vector<WorldEntity>& entities, BlockSource* region, const vec3_t& selfEyes, const std::string& selfName) {
    if (!astralPearlTracker) {
        g_pearls.clear();
        return;
    }
    for (PearlTrail& trail : g_pearls) trail.alive = false;
    int tracked = 0;
    for (const WorldEntity& e : entities) {
        if (e.typeId != kTypeEnderPearl || tracked >= 12) continue;
        tracked++;
        PearlTrail* trail = nullptr;
        for (PearlTrail& t : g_pearls) {
            if (t.id == e.id) trail = &t;
        }
        if (!trail) {
            PearlTrail fresh;
            fresh.id = e.id;
            // who threw it: the player closest to where it appeared
            float bestDistance = pearlDistance3(selfEyes, e.position);
            fresh.owner = selfName;
            for (const PlayerStruct& p : nearPlayerList) {
                if (!p.position) continue;
                vec3_t eyes = *p.position;
                float distance = pearlDistance3(eyes, e.position);
                if (distance < bestDistance) {
                    bestDistance = distance;
                    fresh.owner = p.nickname;
                }
            }
            if (bestDistance > 4.0f) fresh.owner.clear();
            g_pearls.push_back(fresh);
            trail = &g_pearls.back();
        }
        trail->alive = true;
        trail->deadTicks = 0;
        if (trail->points.empty() || pearlDistance3(trail->points.back(), e.position) > 0.05f) {
            trail->points.push_back(e.position);
            if (trail->points.size() > 200) trail->points.erase(trail->points.begin());
        }
        if (astralPearlPredict) predictPearl(*trail, region);
        else trail->predicted.clear();
    }
    for (PearlTrail& trail : g_pearls) {
        if (trail.alive) continue;
        if (trail.deadTicks == 0 && !trail.points.empty()) {
            // it landed: the mark stays where it was last seen
            trail.landing = trail.points.back();
            trail.hasLanding = true;
            trail.predicted.clear();
        }
        trail.deadTicks++;
    }
    g_pearls.erase(std::remove_if(g_pearls.begin(), g_pearls.end(), [](const PearlTrail& t) { return t.deadTicks > 40; }), g_pearls.end());
}

inline void updateLogSpots(LocalPlayer* lp, const vec3_t& feet, bool teleported) {
    if (!astralLogSpot) {
        g_logSpots.clear();
        g_logPrev.clear();
        return;
    }
    std::unordered_map<std::string, LogSeen> current;
    for (const PlayerStruct& p : nearPlayerList) {
        if (p.isBot || !p.position) continue;
        vec3_t pFeet = {p.position->x, p.position->y - 1.62f, p.position->z};
        current[p.nickname] = {pFeet, p.hitBox, p.health, pearlDistance3(feet, pFeet)};
    }
    std::vector<std::pair<std::string, LogSeen>> gone;
    for (const auto& prev : g_logPrev) {
        if (current.count(prev.first)) continue;
        if (prev.second.health > 0 && prev.second.distance <= kLogSpotMaxDistance) gone.push_back(prev);
    }
    // many at once or your own jump: dimension change or teleport, not disconnects
    if (!teleported && gone.size() <= 3) {
        for (const auto& g : gone) {
            g_logSpots.erase(std::remove_if(g_logSpots.begin(), g_logSpots.end(), [&](const LogSpot& e) { return e.name == g.first; }), g_logSpots.end());
            g_logSpots.push_back({g.first, g.second.feet, g.second.hitBox, nowSeconds()});
            if (astralLogSpotNotify && lp) {
                char message[160];
                snprintf(message, sizeof(message), "%s logged out at %.0f, %.0f, %.0f", g.first.c_str(), g.second.feet.x, g.second.feet.y, g.second.feet.z);
                lp->displayClientMessage(message, "");
            }
        }
    }
    double now = nowSeconds();
    g_logSpots.erase(std::remove_if(g_logSpots.begin(), g_logSpots.end(), [&](const LogSpot& e) {
        return current.count(e.name) || now - e.time > astralLogSpotMinutes * 60.0;
    }), g_logSpots.end());
    g_logPrev.clear();
    for (const auto& kv : current) g_logPrev.emplace(kv.first, kv.second);
}

// Publishes the snapshot (game thread -> overlay). Called from NormalTick
// after nearPlayerList is assembled and from the overlay via copyFrame().
inline void onNormalTick(LocalPlayer* lp, BlockSource* region, const std::vector<Mob*>& actors, const vec3_t& cameraPos) {
    std::vector<WorldEntity> entities;
    entities.reserve(actors.size());
    for (Mob* object : actors) {
        if (object == (Mob*)lp) continue;
        vec3_t* targetPos = object->getPosition();
        vec2_t* targetHitBox = object->getAABBDim();
        if (!targetPos || !targetHitBox) continue;
        entities.push_back({(uintptr_t)object, object->getEntityTypeId(), *targetPos, *targetHitBox});
    }
    vec3_t eyes = cameraPos;
    vec3_t feet = {eyes.x, eyes.y - 1.62f, eyes.z};
    bool teleported = g_hasLastFeet && pearlDistance3(feet, g_lastFeet) > 10.0f;
    g_lastFeet = feet;
    g_hasLastFeet = true;

    Snapshot snap;
    if (lp && region) {
        if (astralHoleEsp) holeEspTick(region, feet, snap.holes);
        else if (!g_holes.empty()) holeEspReset();
        if (astralAllEsp) {
            allEspUpdateFilter();
            allEspScanBlocks(region, eyes, snap.blocks);
            allEspCollectEntities(entities, eyes, snap.entities);
            snap.found = (int)g_allEspBlocks.size();
        } else if (g_allEspFilterHash) {
            allEspReset();
        }
        // both helpers self-clear when their module is disabled
        updatePearls(entities, region, eyes, lp->getName());
        updateLogSpots(lp, feet, teleported);
    } else if (lp) {
        updatePearls(entities, region, eyes, lp->getName());
        updateLogSpots(lp, feet, teleported);
    }
    snap.pearls = g_pearls;
    snap.logSpots = g_logSpots;

    std::lock_guard<std::mutex> lock(g_worldMutex);
    g_shared = std::move(snap);
}

// ---------------------------------------------------------------- ESP helpers
inline ImVec4 espHealthColor(float healthRatio) {
    float r = std::clamp(healthRatio, 0.0f, 1.0f);
    ImVec4 danger(244 / 255.0f, 96 / 255.0f, 128 / 255.0f, 1.0f);
    ImVec4 warning(251 / 255.0f, 191 / 255.0f, 36 / 255.0f, 1.0f);
    ImVec4 healthy(110 / 255.0f, 231 / 255.0f, 160 / 255.0f, 1.0f);
    if (r < 0.5f) {
        float t = r * 2.0f;
        return ImVec4(danger.x + (warning.x - danger.x) * t, danger.y + (warning.y - danger.y) * t, danger.z + (warning.z - danger.z) * t, 1.0f);
    }
    float t = (r - 0.5f) * 2.0f;
    return ImVec4(warning.x + (healthy.x - warning.x) * t, warning.y + (healthy.y - warning.y) * t, warning.z + (healthy.z - warning.z) * t, 1.0f);
}

inline ImVec4 espPaletteColor() {
    return accentColor(1.0f);
}

// Distance factor for the ESP box (and outline) thickness; 1.0 when disabled.
inline float espDistanceFactor(const vec3_t& cameraPos, const vec3_t* targetPos) {
    if (!astralEspDistanceScale || !targetPos) return 1.0f;
    float dx = cameraPos.x - targetPos->x, dy = cameraPos.y - targetPos->y, dz = cameraPos.z - targetPos->z;
    float distance = sqrtf(dx * dx + dy * dy + dz * dz);
    if (distance < 0.1f) distance = 0.1f;
    return std::clamp(12.0f / distance, 0.5f, 1.6f);
}

// ---------------------------------------------------------------- Overlay
static Snapshot g_frame;

inline void copyFrame() {
    std::lock_guard<std::mutex> lock(g_worldMutex);
    g_frame = g_shared;
}

inline void drawWorldLineOutlined(ImDrawList* draw_list, const vec3_t& a, const vec3_t& b, ImU32 color, ImU32 outline, float thickness, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    drawWorldLine(draw_list, glm::vec3(a.x, a.y, a.z), glm::vec3(b.x, b.y, b.z), outline, thickness + 2.0f * scaleGlobal, cam, axisFov, displaySize, viewMatrix);
    drawWorldLine(draw_list, glm::vec3(a.x, a.y, a.z), glm::vec3(b.x, b.y, b.z), color, thickness, cam, axisFov, displaySize, viewMatrix);
}

inline void drawHoles(ImDrawList* draw_list, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    for (const HoleEntry& h : g_frame.holes) {
        const float* rgb = h.type == kHoleBedrock ? astralHoleBedrockColor : h.type == kHoleObsidian ? astralHoleObsidianColor : astralHoleMixedColor;
        glm::vec3 lo((float)h.x, (float)h.y, (float)h.z);
        glm::vec3 hi(lo.x + (h.shape == 1 ? 2.0f : 1.0f), lo.y + astralHoleEspHeight, lo.z + (h.shape == 2 ? 2.0f : 1.0f));
        if (astralHoleEspFill) drawFillBox(draw_list, lo, hi, colorWithAlpha(rgb, astralHoleEspOpacity), cam, axisFov, displaySize, viewMatrix);
        if (astralHoleEspOutline) drawWireBox(draw_list, lo, hi, colorWithAlpha(rgb, 0.95f), 1.6f * scaleGlobal, cam, axisFov, displaySize, viewMatrix);
    }
}

inline void allEspDrawBox(ImDrawList* draw_list, const EspBox& box, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    glm::vec3 lo(box.loX, box.loY, box.loZ), hi(box.hiX, box.hiY, box.hiZ);
    if (astralAllEspMode != 1) {
        // fill is a faint face tint; wire box on top
        float alpha = std::clamp(astralAllEspOpacity, 0.05f, 1.0f);
        ImU32 fill = (box.color & 0x00FFFFFF) | ((ImU32)(alpha * 255.0f) << 24);
        drawFillBox(draw_list, lo, hi, fill, cam, axisFov, displaySize, viewMatrix);
        drawWireBox(draw_list, lo, hi, box.color, 1.5f * scaleGlobal, cam, axisFov, displaySize, viewMatrix);
    }
    if (astralAllEspMode != 2) {
        glm::vec2 screen;
        if (project((lo + hi) * 0.5f, cam, axisFov, displaySize, viewMatrix, screen)) {
            ImVec2 tracerEnd(screen.x, screen.y);
            ImVec2 origin(displaySize.x * 0.5f, displaySize.y);
            draw_list->AddLine(origin, tracerEnd, (box.color & 0x00FFFFFF) | (160u << 24), 1.2f * scaleGlobal);
        }
    }
}

inline void drawAllEsp(ImDrawList* draw_list, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    for (const EspBox& box : g_frame.blocks) allEspDrawBox(draw_list, box, cam, axisFov, displaySize, viewMatrix);
    for (const EspBox& box : g_frame.entities) allEspDrawBox(draw_list, box, cam, axisFov, displaySize, viewMatrix);
}

inline void drawChunkBorders(ImDrawList* draw_list, const vec3_t& cameraPos, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    float feetY = cameraPos.y - 1.62f;
    float cx = floorf(cameraPos.x / 16.0f) * 16.0f;
    float cz = floorf(cameraPos.z / 16.0f) * 16.0f;
    float baseY = floorf(feetY);
    float bottom = baseY - 16.0f, top = baseY + 24.0f;
    ImU32 main = IM_COL32(179, 0, 255, 230);
    ImU32 ring = IM_COL32(179, 0, 255, 115);
    ImU32 neighbor = IM_COL32(251, 191, 36, 140);
    float thick = 1.6f * scaleGlobal;
    for (int dx = -1; dx <= 2; dx++) {
        for (int dz = -1; dz <= 2; dz++) {
            glm::vec3 base(cx + dx * 16.0f, bottom, cz + dz * 16.0f);
            bool own = (dx == 0 || dx == 1) && (dz == 0 || dz == 1);
            drawWorldLine(draw_list, base, glm::vec3(base.x, top, base.z), own ? main : neighbor, own ? thick * 1.4f : thick, cam, axisFov, displaySize, viewMatrix);
        }
    }
    for (float y = baseY - 8.0f; y <= baseY + 16.0f; y += 4.0f) {
        glm::vec3 a(cx, y, cz), b(cx + 16, y, cz), c(cx + 16, y, cz + 16), d(cx, y, cz + 16);
        drawWorldLine(draw_list, a, b, ring, thick, cam, axisFov, displaySize, viewMatrix);
        drawWorldLine(draw_list, b, c, ring, thick, cam, axisFov, displaySize, viewMatrix);
        drawWorldLine(draw_list, c, d, ring, thick, cam, axisFov, displaySize, viewMatrix);
        drawWorldLine(draw_list, d, a, ring, thick, cam, axisFov, displaySize, viewMatrix);
    }
}

inline void drawPearls(ImDrawList* draw_list, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    float thickness = 2.0f * scaleGlobal;
    for (const PearlTrail& trail : g_frame.pearls) {
        float fade = trail.alive ? 1.0f : std::clamp(1.0f - trail.deadTicks / 40.0f, 0.0f, 1.0f);
        ImU32 color = colorWithAlpha(astralPearlColor, fade);
        ImU32 outline = IM_COL32(0, 0, 0, (ImU32)(180.0f * fade));
        for (size_t i = 1; i < trail.points.size(); i++) {
            drawWorldLineOutlined(draw_list, trail.points[i - 1], trail.points[i], color, outline, thickness, cam, axisFov, displaySize, viewMatrix);
        }
        ImU32 predicted = colorWithAlpha(astralPearlColor, 0.45f * fade);
        for (size_t i = 1; i < trail.predicted.size(); i++) {
            drawWorldLine(draw_list, glm::vec3(trail.predicted[i - 1].x, trail.predicted[i - 1].y, trail.predicted[i - 1].z), glm::vec3(trail.predicted[i].x, trail.predicted[i].y, trail.predicted[i].z), predicted, thickness * 0.75f, cam, axisFov, displaySize, viewMatrix);
        }
        if (trail.hasLanding) {
            glm::vec3 p(trail.landing.x, trail.landing.y, trail.landing.z);
            drawWireBox(draw_list, p - glm::vec3(0.3f), p + glm::vec3(0.3f), color, thickness, cam, axisFov, displaySize, viewMatrix);
        }
        if (astralPearlOwner && !trail.owner.empty() && !trail.points.empty()) {
            const vec3_t& head = trail.alive ? trail.points.back() : trail.landing;
            drawWorldText(draw_list, glm::vec3(head.x, head.y + 0.6f, head.z), trail.owner.c_str(), IM_COL32(255, 255, 255, (ImU32)(255.0f * fade)), ImGui::GetFontSize() * 0.85f, cam, axisFov, displaySize, viewMatrix);
        }
    }
}

inline void drawLogSpots(ImDrawList* draw_list, glm::vec3 cam, glm::vec2 axisFov, glm::vec2 displaySize, glm::mat4 viewMatrix) {
    double now = nowSeconds();
    float thickness = 2.0f * scaleGlobal;
    for (const LogSpot& e : g_frame.logSpots) {
        float half = std::max(e.hitBox.x, 0.6f) * 0.5f;
        float height = e.hitBox.y > 0.1f ? e.hitBox.y : 1.8f;
        glm::vec3 lo(e.feet.x - half, e.feet.y, e.feet.z - half);
        glm::vec3 hi(e.feet.x + half, e.feet.y + height, e.feet.z + half);
        drawFillBox(draw_list, lo, hi, colorWithAlpha(astralLogSpotColor, 0.16f), cam, axisFov, displaySize, viewMatrix);
        drawWireBox(draw_list, lo, hi, colorWithAlpha(astralLogSpotColor, 0.9f), thickness, cam, axisFov, displaySize, viewMatrix);
        int ago = (int)(now - e.time);
        char label[192];
        snprintf(label, sizeof(label), "%s · %d:%02d ago", e.name.c_str(), ago / 60, ago % 60);
        drawWorldText(draw_list, glm::vec3(e.feet.x, e.feet.y + height + 0.35f, e.feet.z), label, IM_COL32(255, 255, 255, 235), ImGui::GetFontSize() * 0.85f, cam, axisFov, displaySize, viewMatrix);
    }
}

inline void drawScreenTint(ImDrawList* draw_list) {
    draw_list->AddRectFilled(ImVec2(0, 0), ImVec2((float)screenWidth, (float)screenHeight), colorWithAlpha(astralScreenTintColor, astralScreenTintColor[3]));
}

inline void drawCustomText(ImDrawList* draw_list) {
    std::string text;
    {
        // the value is written from the menu thread; draw what was committed
        text = astralCustomTextValue;
    }
    // trim trailing spaces the Android text field leaves behind
    while (!text.empty() && (text.back() == ' ' || text.back() == '\n')) text.pop_back();
    if (text.empty()) return;
    float font = 30.0f * scaleGlobal * astralCustomTextSize;
    ImVec2 size = ImGui::CalcTextSize(text.c_str());
    float k = font / ImGui::GetFontSize();
    float textWidth = size.x * k;
    ImVec2 pos((screenWidth - textWidth) * 0.5f, screenHeight * 0.08f);
    // purple glow under the white glyphs, the Astral signature
    draw_list->AddText(nullptr, font, ImVec2(pos.x + 1.5f, pos.y + 1.5f), IM_COL32(179, 0, 255, 200), text.c_str());
    draw_list->AddText(nullptr, font, pos, IM_COL32(255, 255, 255, 255), text.c_str());
}

// ---- HUD image ----
static GLuint g_hudImageTexture = 0;
static int g_hudImageW = 0, g_hudImageH = 0;
static bool g_hudImageTried = false;

inline void hudImageReset() {
    // Forget the texture name after Android destroys/recreates the overlay GL context.
    g_hudImageTexture = 0;
    g_hudImageW = g_hudImageH = 0;
    g_hudImageTried = false;
}

inline std::string hudImageBasePath() {
    return std::string("/data/data/") + GameName + "/xal/hud";
}

inline void loadHudImage() {
    g_hudImageTried = true;
    if (g_hudImageTexture) {
        glDeleteTextures(1, &g_hudImageTexture);
        g_hudImageTexture = 0;
    }
    g_hudImageW = g_hudImageH = 0;
    std::string data;
    for (const char* ext : {".png", ".jpg"}) {
        std::ifstream file(hudImageBasePath() + ext, std::ios::binary);
        if (file) data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        if (!data.empty()) break;
    }
    if (data.empty()) return;
    g_hudImageTexture = CreateTextureFromMemoryPNG((const unsigned char*)data.data(), (int)data.size());
    int w = 0, h = 0, channels = 0;
    if (g_hudImageTexture && stbi_info_from_memory((const stbi_uc*)data.data(), (int)data.size(), &w, &h, &channels)) {
        g_hudImageW = w;
        g_hudImageH = h;
    }
}

inline bool hudImageLoaded() {
    if (!g_hudImageTried) loadHudImage();
    return g_hudImageTexture != 0;
}

inline void drawHudImage(ImDrawList* draw_list) {
    if (!g_hudImageTried) loadHudImage();
    if (!g_hudImageTexture) return;
    // longest side measures 240 px at scale 1; anchored top-right below the top bar
    float longest = (float)std::max(g_hudImageW, g_hudImageH);
    float k = 240.0f * scaleGlobal * astralHudImageScale / std::max(longest, 1.0f);
    ImVec2 size(g_hudImageW * k, g_hudImageH * k);
    ImVec2 pos(screenWidth - size.x - 20.0f * scaleGlobal, screenHeight * 0.08f);
    draw_list->AddImage((ImTextureID)(intptr_t)g_hudImageTexture, pos, ImVec2(pos.x + size.x, pos.y + size.y), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, (ImU32)(std::clamp(astralHudImageOpacity, 0.0f, 1.0f) * 255.0f)));
}

// ---- Damage numbers ----
struct DamagePopup {
    ImVec2 position;
    int amount;
    bool heal;
    float life;
};
static std::vector<DamagePopup> g_damagePopups;
static std::unordered_map<std::string, int> g_lastHealth;
static std::unordered_map<std::string, float> g_lastSeen;

inline void drawDamageIndicators(ImDrawList* draw_list, vec3_t cameraPos, glm::vec2 axisFov, glm::mat4 viewMatrix) {
    if (!astralDmgIndicators) {
        if (!g_damagePopups.empty()) g_damagePopups.clear();
        if (!g_lastHealth.empty()) g_lastHealth.clear();
        if (!g_lastSeen.empty()) g_lastSeen.clear();
        return;
    }

    glm::vec2 displaySize(screenWidth, screenHeight);
    glm::vec3 camPos(cameraPos.x, cameraPos.y, cameraPos.z);
    float now = (float)ImGui::GetTime();
    float fontSize = 26.0f * scaleGlobal * std::clamp(astralDmgSize, 0.5f, 2.5f);

    for (PlayerStruct& player : nearPlayerList) {
        g_lastSeen[player.nickname] = now;
        auto previous = g_lastHealth.find(player.nickname);
        if (previous == g_lastHealth.end()) {
            g_lastHealth[player.nickname] = player.health;
            continue;
        }
        if (previous->second == player.health) continue;
        int delta = previous->second - player.health;
        previous->second = player.health;
        if (delta == 0 || !player.position) continue;

        glm::vec2 screenPos;
        float correctedPosY = player.position->y - 1.62f + player.hitBox.y + 0.4f;
        if (!OWorldToScreen(camPos, glm::vec3(player.position->x, correctedPosY, player.position->z), screenPos, axisFov, displaySize, viewMatrix)) {
            continue;
        }
        DamagePopup popup;
        popup.position = ImVec2(screenPos.x, screenPos.y);
        popup.amount = delta > 0 ? delta : -delta;
        popup.heal = delta < 0;
        popup.life = 0.0f;
        g_damagePopups.push_back(popup);
    }

    // prune players that disappeared from the world after 3 s
    for (auto it = g_lastSeen.begin(); it != g_lastSeen.end();) {
        if (now - it->second > 3.0f) {
            g_lastHealth.erase(it->first);
            it = g_lastSeen.erase(it);
        } else {
            ++it;
        }
    }

    float deltaTime = ImGui::GetIO().DeltaTime;
    const float lifetime = std::clamp(astralDmgDuration, 0.3f, 4.0f);
    for (auto it = g_damagePopups.begin(); it != g_damagePopups.end();) {
        it->life += deltaTime;
        if (it->life >= lifetime) {
            it = g_damagePopups.erase(it);
            continue;
        }
        float progress = it->life / lifetime;
        float alpha = 1.0f - progress;
        float rise = 60.0f * scaleGlobal * progress;

        char text[16];
        snprintf(text, sizeof(text), "%s%d", it->heal ? "+" : "-", it->amount);
        ImVec2 size = ImGui::CalcTextSize(text);
        float k = fontSize / ImGui::GetFontSize();
        ImVec2 pos(it->position.x - size.x * k * 0.5f, it->position.y - rise);

        ImVec4 color;
        if (it->heal) color = ImVec4(110 / 255.0f, 231 / 255.0f, 160 / 255.0f, alpha);
        else if (astralDmgColorMode == 1) color = accentColor(alpha);
        else if (astralDmgColorMode == 2) color = ImVec4(astralDmgColor[0], astralDmgColor[1], astralDmgColor[2], alpha);
        else color = ImVec4(244 / 255.0f, 96 / 255.0f, 128 / 255.0f, alpha);
        ImU32 outline = IM_COL32(0, 0, 0, (ImU32)(230 * alpha));

        draw_list->AddText(nullptr, fontSize, ImVec2(pos.x - 1, pos.y - 1), outline, text);
        draw_list->AddText(nullptr, fontSize, ImVec2(pos.x + 1, pos.y + 1), outline, text);
        draw_list->AddText(nullptr, fontSize, ImVec2(pos.x - 1, pos.y + 1), outline, text);
        draw_list->AddText(nullptr, fontSize, ImVec2(pos.x + 1, pos.y - 1), outline, text);
        draw_list->AddText(nullptr, fontSize, pos, ImGui::ColorConvertFloat4ToU32(color), text);
        ++it;
    }
}

// Frame entry: draws everything this module owns. Called from the menu frame
// before the ESP so the world marks sit underneath it.
inline void draw(ImDrawList* draw_list, vec3_t cameraPos, glm::vec2 axisFov, glm::mat4 viewMatrix) {
    copyFrame();
    glm::vec3 cam(cameraPos.x, cameraPos.y, cameraPos.z);
    glm::vec2 displaySize(screenWidth, screenHeight);
    if (astralScreenTint) drawScreenTint(draw_list);
    if (astralChunkBorders) drawChunkBorders(draw_list, cameraPos, cam, axisFov, displaySize, viewMatrix);
    if (astralHoleEsp) drawHoles(draw_list, cam, axisFov, displaySize, viewMatrix);
    if (astralAllEsp) drawAllEsp(draw_list, cam, axisFov, displaySize, viewMatrix);
    if (astralPearlTracker) drawPearls(draw_list, cam, axisFov, displaySize, viewMatrix);
    if (astralLogSpot) drawLogSpots(draw_list, cam, axisFov, displaySize, viewMatrix);
    if (astralDmgIndicators) drawDamageIndicators(draw_list, cameraPos, axisFov, viewMatrix);
    if (astralCustomText) drawCustomText(draw_list);
    if (astralHudImage) drawHudImage(draw_list);
}

// InMainMenu: drop everything (like Gatyo's InMainMenu hook).
inline int allEspFoundCount() {
    std::lock_guard<std::mutex> lock(g_worldMutex);
    return g_shared.found;
}

inline void worldRenderReset() {
    holeEspReset();
    allEspReset();
    g_pearls.clear();
    g_logSpots.clear();
    g_logPrev.clear();
    g_hasLastFeet = false;
    g_damagePopups.clear();
    g_lastHealth.clear();
    g_lastSeen.clear();
    std::lock_guard<std::mutex> lock(g_worldMutex);
    g_shared = Snapshot();
}

}
