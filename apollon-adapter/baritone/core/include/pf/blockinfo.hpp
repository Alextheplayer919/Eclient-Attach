#pragma once

#include <limits>
#include <string>

enum class ToolType { None, Pickaxe, Axe, Shovel, Hoe, Shears, Sword };

// Static knowledge about a block type: what it does to movement, and how long
// it takes to break. Values are the vanilla ones, expressed in seconds at 20 tps.
struct BlockTraits {
    std::string id;
    bool solid = true;
    bool liquid = false;
    bool replaceable = false;  // air, grass, snow layer, water source
    bool hazardous = false;    // lava, fire, cactus
    bool flammable = false;
    bool log = false;
    double hardness = 1.0;     // negative means unbreakable
    int harvestLevel = 0;      // 0 hand/wood, 1 stone, 2 iron, 3 diamond, 4 netherite
    ToolType tool = ToolType::None;  // tool that receives the speed bonus
    double walkMultiplier = 1.0;     // < 1 slower, > 1 faster
};

inline double toolSpeed(ToolType type, int tier) {
    if (type == ToolType::None || tier <= 0) return 1.0;
    switch (tier) {
        case 1: return 2.0;   // wood / gold
        case 2: return 4.0;   // stone
        case 3: return 6.0;   // iron
        case 4: return 8.0;   // diamond
        default: return 9.0;  // netherite
    }
}

inline bool canHarvest(const BlockTraits& traits, int heldLevel) {
    return heldLevel >= traits.harvestLevel;
}

// Vanilla formula: damage per tick = speed / hardness / (canHarvest ? 30 : 100).
inline double breakSeconds(const BlockTraits& traits, ToolType held, int heldLevel) {
    if (traits.hardness < 0.0) return std::numeric_limits<double>::infinity();
    if (traits.hardness == 0.0) return 0.0;
    const bool correctTool = traits.tool == ToolType::None || traits.tool == held;
    const double speed = correctTool ? toolSpeed(held, heldLevel) : 1.0;
    const double divisor = canHarvest(traits, heldLevel) ? 30.0 : 100.0;
    const double ticks = traits.hardness * divisor / speed;
    return ticks / 20.0;
}
