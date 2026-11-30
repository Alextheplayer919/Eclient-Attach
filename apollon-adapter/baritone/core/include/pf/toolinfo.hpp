#pragma once

#include <string>
#include <vector>

#include "pf/blockinfo.hpp"

// What a held item is good for. `known` is false for anything that is not a
// tool, in which case type/tier are the bare-hand defaults.
struct ToolInfo {
    ToolType type = ToolType::None;
    int tier = 0;
    bool known = false;
};

// Recognises vanilla tool ids: wooden/golden/copper/stone/iron/diamond/netherite
// prefixed pickaxe, axe, shovel, hoe, sword, plus shears.
ToolInfo toolInfoFor(const std::string& itemId);

// Fastest inventory tool that can actually harvest the block. Falls back to the
// bare hand when nothing in the inventory works.
ToolInfo bestToolFor(const BlockTraits& block, const std::vector<std::string>& inventory);
