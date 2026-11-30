#include "pf/toolinfo.hpp"

#include <string_view>

namespace {

bool endsWith(const std::string& value, std::string_view suffix) {
    return value.size() >= suffix.size() &&
           value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool startsWith(const std::string& value, std::string_view prefix) {
    return value.size() >= prefix.size() && value.compare(0, prefix.size(), prefix) == 0;
}

std::string bare(const std::string& id) {
    const std::size_t colon = id.find(':');
    return colon == std::string::npos ? id : id.substr(colon + 1);
}

int tierFor(const std::string& name) {
    if (startsWith(name, "wooden_") || startsWith(name, "golden_")) return 1;
    if (startsWith(name, "stone_") || startsWith(name, "copper_")) return 2;
    if (startsWith(name, "iron_")) return 3;
    if (startsWith(name, "diamond_")) return 4;
    if (startsWith(name, "netherite_")) return 5;
    return 0;
}

}  // namespace

ToolInfo toolInfoFor(const std::string& itemId) {
    const std::string name = bare(itemId);
    if (name == "shears") return {ToolType::Shears, 1, true};

    ToolType type = ToolType::None;
    if (endsWith(name, "_pickaxe")) type = ToolType::Pickaxe;
    else if (endsWith(name, "_axe")) type = ToolType::Axe;
    else if (endsWith(name, "_shovel")) type = ToolType::Shovel;
    else if (endsWith(name, "_hoe")) type = ToolType::Hoe;
    else if (endsWith(name, "_sword")) type = ToolType::Sword;
    else return {};

    const int tier = tierFor(name);
    if (tier == 0) return {};
    return {type, tier, true};
}

ToolInfo bestToolFor(const BlockTraits& block, const std::vector<std::string>& inventory) {
    ToolInfo best;  // bare hand: tier 0, still harvests level-0 blocks
    double bestSeconds = breakSeconds(block, ToolType::None, 0);

    for (const std::string& item : inventory) {
        const ToolInfo candidate = toolInfoFor(item);
        if (!candidate.known) continue;
        if (!canHarvest(block, candidate.tier)) continue;

        const double seconds = breakSeconds(block, candidate.type, candidate.tier);
        if (seconds < bestSeconds) {
            bestSeconds = seconds;
            best = candidate;
        }
    }
    return best;
}
