#include "pf/value.hpp"

#include <string_view>

namespace {

bool contains(const std::string& value, std::string_view needle) {
    return value.find(needle) != std::string::npos;
}

}  // namespace

double blockValue(const BlockTraits& traits) {
    const std::string& id = traits.id;
    if (contains(id, "diamond") || contains(id, "emerald") || contains(id, "ancient_debris") ||
        contains(id, "netherite")) {
        return 100.0;
    }
    if (contains(id, "gold")) return 40.0;
    if (contains(id, "iron")) return 30.0;
    if (contains(id, "redstone")) return 25.0;
    if (contains(id, "lapis")) return 20.0;
    if (contains(id, "copper")) return 10.0;
    if (contains(id, "coal")) return 8.0;
    if (traits.log) return 6.0;
    if (contains(id, "shulker") || contains(id, "chest") || contains(id, "barrel")) return 5.0;
    if (contains(id, "planks")) return 4.0;
    if (!traits.solid) return 0.0;
    return 1.0;
}

std::string cheapestBuildingBlock(const BlockRegistry& registry,
                                  const std::vector<std::string>& inventory) {
    std::string best;
    double bestValue = 0.0;
    for (const std::string& item : inventory) {
        if (!registry.contains(item)) continue;
        const BlockTraits& traits = registry.traits(item);
        if (!traits.solid || traits.liquid) continue;

        const double value = blockValue(traits);
        if (best.empty() || value < bestValue || (value == bestValue && item < best)) {
            best = item;
            bestValue = value;
        }
    }
    return best;
}
