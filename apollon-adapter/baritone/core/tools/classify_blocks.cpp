#include <iostream>
#include <string>

#include "pf/blockinfer.hpp"

// Reads block ids on stdin (one per line) and prints the inferred traits as TSV:
// id, solid, hardness, harvest_level, tool, walk_multiplier
int main() {
    std::string id;
    while (std::getline(std::cin, id)) {
        if (id.empty()) continue;
        const BlockTraits traits = inferBlockTraits(id);
        std::cout << id << '\t' << (traits.solid ? "solid" : "pass") << '\t' << traits.hardness
                  << '\t' << traits.harvestLevel << '\t' << static_cast<int>(traits.tool) << '\t'
                  << traits.walkMultiplier << '\n';
    }
    return 0;
}
