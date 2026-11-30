#include "pf/blockregistry.hpp"

#include <algorithm>

namespace {

struct GeneratedEntry {
    const char* id;
    bool solid;
    double hardness;
    int harvestLevel;
    ToolType tool;
};

#include "generated_blocks.inc"

BlockTraits solidBlock(const std::string& id, double hardness, int level, ToolType tool) {
    BlockTraits traits;
    traits.id = id;
    traits.hardness = hardness;
    traits.harvestLevel = level;
    traits.tool = tool;
    return traits;
}

BlockTraits airBlock(const std::string& id) {
    BlockTraits traits;
    traits.id = id;
    traits.solid = false;
    traits.replaceable = true;
    traits.hardness = 0.0;
    return traits;
}

BlockTraits liquidBlock(const std::string& id, bool hot) {
    BlockTraits traits;
    traits.id = id;
    traits.solid = false;
    traits.liquid = true;
    traits.replaceable = true;
    traits.hazardous = hot;
    traits.hardness = 100.0;
    return traits;
}

}  // namespace

BlockRegistry::BlockRegistry() {
    unknown_.id = "minecraft:unknown";

    for (const char* id : {"minecraft:air", "minecraft:cave_air", "minecraft:void_air"}) {
        define(airBlock(id));
    }
    define(liquidBlock("minecraft:water", false));
    define(liquidBlock("minecraft:flowing_water", false));
    define(liquidBlock("minecraft:lava", true));
    define(liquidBlock("minecraft:flowing_lava", true));

    define(solidBlock("minecraft:stone", 1.5, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:cobblestone", 2.0, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:granite", 1.5, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:diorite", 1.5, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:andesite", 1.5, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:deepslate", 3.0, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:tuff", 1.5, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:calcite", 0.75, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:basalt", 1.25, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:blackstone", 1.5, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:netherrack", 0.4, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:end_stone", 3.0, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:obsidian", 50.0, 3, ToolType::Pickaxe));
    define(solidBlock("minecraft:crying_obsidian", 50.0, 3, ToolType::Pickaxe));
    define(solidBlock("minecraft:bedrock", -1.0, 4, ToolType::Pickaxe));

    define(solidBlock("minecraft:coal_ore", 3.0, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:iron_ore", 3.0, 1, ToolType::Pickaxe));
    define(solidBlock("minecraft:copper_ore", 3.0, 1, ToolType::Pickaxe));
    define(solidBlock("minecraft:lapis_ore", 3.0, 1, ToolType::Pickaxe));
    define(solidBlock("minecraft:gold_ore", 3.0, 2, ToolType::Pickaxe));
    define(solidBlock("minecraft:redstone_ore", 3.0, 2, ToolType::Pickaxe));
    define(solidBlock("minecraft:diamond_ore", 3.0, 2, ToolType::Pickaxe));
    define(solidBlock("minecraft:emerald_ore", 3.0, 2, ToolType::Pickaxe));
    define(solidBlock("minecraft:deepslate_diamond_ore", 4.5, 2, ToolType::Pickaxe));
    define(solidBlock("minecraft:deepslate_gold_ore", 4.5, 2, ToolType::Pickaxe));
    define(solidBlock("minecraft:deepslate_iron_ore", 4.5, 1, ToolType::Pickaxe));
    define(solidBlock("minecraft:ancient_debris", 30.0, 3, ToolType::Pickaxe));

    define(solidBlock("minecraft:dirt", 0.5, 0, ToolType::Shovel));
    define(solidBlock("minecraft:coarse_dirt", 0.5, 0, ToolType::Shovel));
    define(solidBlock("minecraft:grass_block", 0.6, 0, ToolType::Shovel));
    define(solidBlock("minecraft:podzol", 0.5, 0, ToolType::Shovel));
    define(solidBlock("minecraft:mycelium", 0.6, 0, ToolType::Shovel));
    define(solidBlock("minecraft:farmland", 0.6, 0, ToolType::Shovel));
    define(solidBlock("minecraft:sand", 0.5, 0, ToolType::Shovel));
    define(solidBlock("minecraft:red_sand", 0.5, 0, ToolType::Shovel));
    define(solidBlock("minecraft:gravel", 0.6, 0, ToolType::Shovel));
    define(solidBlock("minecraft:clay", 0.6, 0, ToolType::Shovel));
    define(solidBlock("minecraft:mud", 0.5, 0, ToolType::Shovel));
    define(solidBlock("minecraft:snow_block", 0.2, 0, ToolType::Shovel));

    {
        BlockTraits soulSand = solidBlock("minecraft:soul_sand", 0.5, 0, ToolType::Shovel);
        soulSand.walkMultiplier = 0.4;
        define(soulSand);
        BlockTraits soulSoil = soulSand;
        soulSoil.id = "minecraft:soul_soil";
        define(soulSoil);
    }
    {
        BlockTraits ice = solidBlock("minecraft:ice", 0.5, 0, ToolType::Pickaxe);
        ice.walkMultiplier = 1.3;
        define(ice);
        BlockTraits packedIce = ice;
        packedIce.id = "minecraft:packed_ice";
        define(packedIce);
        BlockTraits blueIce = ice;
        blueIce.id = "minecraft:blue_ice";
        blueIce.hardness = 2.8;
        define(blueIce);
    }

    for (const char* wood : {"oak", "spruce", "birch", "jungle", "acacia", "dark_oak",
                             "mangrove", "cherry", "pale_oak"}) {
        const std::string base = std::string("minecraft:") + wood;

        BlockTraits log = solidBlock(base + "_log", 2.0, 0, ToolType::Axe);
        log.log = true;
        log.flammable = true;
        define(log);
        BlockTraits strippedLog = log;
        strippedLog.id = base + "_stripped_log";
        define(strippedLog);
        BlockTraits woodBlock = log;
        woodBlock.id = base + "_wood";
        define(woodBlock);

        BlockTraits planks = solidBlock(base + "_planks", 2.0, 0, ToolType::Axe);
        planks.flammable = true;
        define(planks);

        BlockTraits leaves = solidBlock(base + "_leaves", 0.2, 0, ToolType::None);
        leaves.flammable = true;
        define(leaves);
    }

    for (const char* plant : {"minecraft:grass", "minecraft:short_grass", "minecraft:tall_grass",
                              "minecraft:fern", "minecraft:dandelion", "minecraft:poppy",
                              "minecraft:oak_sapling", "minecraft:wheat", "minecraft:sugar_cane",
                              "minecraft:torch", "minecraft:snow_layer", "minecraft:redstone_torch"}) {
        define(airBlock(plant));
    }

    {
        BlockTraits fire = airBlock("minecraft:fire");
        fire.hazardous = true;
        define(fire);
        BlockTraits cactus = solidBlock("minecraft:cactus", 0.4, 0, ToolType::None);
        cactus.hazardous = true;
        define(cactus);
    }

    define(solidBlock("minecraft:chest", 2.5, 0, ToolType::Axe));
    define(solidBlock("minecraft:barrel", 2.5, 0, ToolType::Axe));
    define(solidBlock("minecraft:crafting_table", 2.5, 0, ToolType::Axe));
    define(solidBlock("minecraft:furnace", 3.5, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:bookshelf", 1.5, 0, ToolType::Axe));
    define(solidBlock("minecraft:glass", 0.3, 0, ToolType::None));
    define(solidBlock("minecraft:glowstone", 0.3, 0, ToolType::None));
    define(solidBlock("minecraft:sea_lantern", 0.3, 0, ToolType::None));
    define(solidBlock("minecraft:terracotta", 1.25, 0, ToolType::Pickaxe));
    define(solidBlock("minecraft:wool", 0.8, 0, ToolType::None));

    // Vanilla numbers from minecraft-data win over the curated fallbacks above;
    // the curated pass still owns flags (hazardous, flammable, walk multiplier).
    for (const GeneratedEntry& entry : kGeneratedBlocks) {
        BlockTraits merged = traits(entry.id);
        merged.solid = entry.solid;
        merged.hardness = entry.hardness;
        merged.harvestLevel = entry.harvestLevel;
        merged.tool = entry.tool;
        define(merged);
    }
}

void BlockRegistry::define(const BlockTraits& traits) { table_[traits.id] = traits; }

bool BlockRegistry::contains(const std::string& id) const {
    return table_.find(id) != table_.end();
}

const BlockTraits& BlockRegistry::traits(const std::string& id) const {
    const auto it = table_.find(id);
    if (it != table_.end()) return it->second;
    unknown_ = inferBlockTraits(id);
    return unknown_;
}

BlockWorld::BlockWorld(const BlockSource& source, const BlockRegistry& registry)
    : source_(source), registry_(registry) {}

bool BlockWorld::isSolid(const BlockPos& pos) const { return traitsAt(pos).solid; }

const BlockTraits& BlockWorld::traitsAt(const BlockPos& pos) const {
    return registry_.traits(source_.blockAt(pos));
}

std::vector<BlockPos> BlockWorld::findBlocks(const std::string& id, const BlockPos& center,
                                             int radius) const {
    std::vector<BlockPos> found;
    for (int x = center.x - radius; x <= center.x + radius; ++x) {
        for (int y = center.y - radius; y <= center.y + radius; ++y) {
            for (int z = center.z - radius; z <= center.z + radius; ++z) {
                const BlockPos pos(x, y, z);
                if (source_.blockAt(pos) == id) found.push_back(pos);
            }
        }
    }
    return found;
}

std::vector<BlockPos> BlockWorld::findBlocksMatching(
    const std::function<bool(const BlockTraits&)>& pred, const BlockPos& center, int radius) const {
    std::vector<BlockPos> found;
    for (int x = center.x - radius; x <= center.x + radius; ++x) {
        for (int y = center.y - radius; y <= center.y + radius; ++y) {
            for (int z = center.z - radius; z <= center.z + radius; ++z) {
                const BlockPos pos(x, y, z);
                if (pred(traitsAt(pos))) found.push_back(pos);
            }
        }
    }
    return found;
}

double BlockWorld::stepCost(const BlockPos& pos) const {
    const BlockTraits& traits = traitsAt(pos);
    if (traits.hazardous) return 1000.0;
    if (traits.liquid) return 4.0;
    const double extra = 1.0 / traits.walkMultiplier - 1.0;
    return extra < -0.4 ? -0.4 : extra;
}
