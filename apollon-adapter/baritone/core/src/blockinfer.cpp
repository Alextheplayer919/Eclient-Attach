#include "pf/blockinfer.hpp"

#include <string_view>

namespace {

bool endsWith(const std::string& value, std::string_view suffix) {
    return value.size() >= suffix.size() &&
           value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool contains(const std::string& value, std::string_view needle) {
    return value.find(needle) != std::string::npos;
}

bool isAny(const std::string& value, std::initializer_list<std::string_view> names) {
    for (const std::string_view name : names) {
        if (value == name) return true;
    }
    return false;
}

std::string bare(const std::string& id) {
    const std::size_t colon = id.find(':');
    return colon == std::string::npos ? id : id.substr(colon + 1);
}

BlockTraits make(const std::string& id, double hardness, int level, ToolType tool) {
    BlockTraits traits;
    traits.id = id;
    traits.hardness = hardness;
    traits.harvestLevel = level;
    traits.tool = tool;
    return traits;
}

BlockTraits plant(const std::string& id) {
    BlockTraits traits = make(id, 0.0, 0, ToolType::None);
    traits.solid = false;
    traits.replaceable = true;
    return traits;
}

}  // namespace

BlockTraits inferBlockTraits(const std::string& id) {
    const std::string name = bare(id);

    if (name == "water" || name == "flowing_water") {
        BlockTraits traits = make(id, 100.0, 0, ToolType::None);
        traits.solid = false;
        traits.liquid = true;
        traits.replaceable = true;
        return traits;
    }
    if (name == "lava" || name == "flowing_lava") {
        BlockTraits traits = make(id, 100.0, 0, ToolType::None);
        traits.solid = false;
        traits.liquid = true;
        traits.replaceable = true;
        traits.hazardous = true;
        return traits;
    }

    if (endsWith(name, "_sapling") || endsWith(name, "_flower") || endsWith(name, "_coral") ||
        endsWith(name, "_stem") || endsWith(name, "_crop") ||
        isAny(name, {"grass", "short_grass", "tall_grass", "fern", "large_fern", "dead_bush",
                     "torch", "soul_torch", "redstone_torch", "sugar_cane", "wheat", "carrots",
                     "potatoes", "beetroots", "vine", "lily_pad", "seagrass", "kelp", "fire",
                     "soul_fire", "snow_layer", "tripwire", "cobweb"})) {
        return plant(id);
    }

    if (endsWith(name, "_log") || endsWith(name, "_wood") || endsWith(name, "_hyphae")) {
        BlockTraits traits = make(id, 2.0, 0, ToolType::Axe);
        traits.log = true;
        traits.flammable = true;
        return traits;
    }
    if (endsWith(name, "_leaves")) {
        BlockTraits traits = make(id, 0.2, 0, ToolType::None);
        traits.flammable = true;
        return traits;
    }
    if (endsWith(name, "_planks") || endsWith(name, "_fence") || endsWith(name, "_fence_gate") ||
        endsWith(name, "_door") || endsWith(name, "_trapdoor") || endsWith(name, "_sign") ||
        endsWith(name, "_button") || endsWith(name, "_pressure_plate")) {
        BlockTraits traits = make(id, 2.0, 0, ToolType::Axe);
        traits.flammable = contains(name, "wood") || contains(name, "planks");
        return traits;
    }

    if (contains(name, "ancient_debris")) return make(id, 30.0, 3, ToolType::Pickaxe);

    if (contains(name, "_ore")) {
        const bool deep = name.rfind("deepslate_", 0) == 0;
        int level = 0;
        if (contains(name, "iron") || contains(name, "copper") || contains(name, "lapis")) level = 1;
        if (contains(name, "gold") || contains(name, "redstone") || contains(name, "diamond") ||
            contains(name, "emerald") || contains(name, "quartz")) {
            level = 2;
        }
        return make(id, deep ? 4.5 : 3.0, level, ToolType::Pickaxe);
    }

    if (name == "iron_block" || name == "raw_iron_block") return make(id, 5.0, 1, ToolType::Pickaxe);
    if (name == "gold_block" || name == "raw_gold_block") return make(id, 3.0, 2, ToolType::Pickaxe);
    if (name == "diamond_block" || name == "emerald_block") return make(id, 5.0, 2, ToolType::Pickaxe);
    if (name == "netherite_block") return make(id, 50.0, 3, ToolType::Pickaxe);
    if (name == "copper_block" || name == "lapis_block" || name == "raw_copper_block") {
        return make(id, 3.0, 1, ToolType::Pickaxe);
    }
    if (name == "coal_block" || name == "redstone_block") return make(id, 5.0, 0, ToolType::Pickaxe);

    if (endsWith(name, "_glass") || endsWith(name, "_pane")) return make(id, 0.3, 0, ToolType::None);

    if (endsWith(name, "_wool") || endsWith(name, "_carpet")) {
        BlockTraits traits = make(id, 0.8, 0, ToolType::None);
        traits.flammable = true;
        return traits;
    }
    if (endsWith(name, "_concrete") || endsWith(name, "_concrete_powder")) {
        return make(id, 1.8, 0, ToolType::Pickaxe);
    }
    if (endsWith(name, "_terracotta") || endsWith(name, "_glazed_terracotta")) {
        return make(id, 1.25, 0, ToolType::Pickaxe);
    }

    if (contains(name, "sandstone")) return make(id, 0.8, 0, ToolType::Pickaxe);
    if (contains(name, "grass_block") || name == "grass_path") return make(id, 0.6, 0, ToolType::Shovel);
    if (contains(name, "soul_sand") || contains(name, "soul_soil")) {
        BlockTraits traits = make(id, 0.5, 0, ToolType::Shovel);
        traits.walkMultiplier = 0.4;
        return traits;
    }
    if (endsWith(name, "ice")) {
        BlockTraits traits = make(id, 0.5, 0, ToolType::Pickaxe);
        traits.walkMultiplier = 1.3;
        return traits;
    }
    if (contains(name, "dirt") || contains(name, "sand") || contains(name, "gravel") ||
        contains(name, "clay") || contains(name, "podzol") || contains(name, "mycelium") ||
        contains(name, "farmland") || endsWith(name, "snow") || endsWith(name, "snow_block")) {
        return make(id, 0.5, 0, ToolType::Shovel);
    }

    if (contains(name, "obsidian")) return make(id, 50.0, 3, ToolType::Pickaxe);
    if (contains(name, "bedrock")) return make(id, -1.0, 4, ToolType::Pickaxe);
    if (contains(name, "deepslate")) return make(id, 3.0, 0, ToolType::Pickaxe);
    if (contains(name, "stone") || contains(name, "tuff") || contains(name, "calcite") ||
        contains(name, "basalt") || contains(name, "blackstone") || contains(name, "netherrack") ||
        contains(name, "prismarine") || contains(name, "purpur") || contains(name, "brick") ||
        contains(name, "cobble") || contains(name, "quartz") || contains(name, "andesite") ||
        contains(name, "diorite") || contains(name, "granite")) {
        return make(id, 1.5, 0, ToolType::Pickaxe);
    }

    if (endsWith(name, "_slab") || endsWith(name, "_stairs") || endsWith(name, "_wall")) {
        return make(id, 2.0, 0, ToolType::Pickaxe);
    }

    BlockTraits fallback;
    fallback.id = id;
    return fallback;
}
