#pragma once

#include <string>
#include <vector>

#include "pf/blockinfo.hpp"
#include "pf/blockregistry.hpp"

// Rough worth of a block, used to decide what is worth mining and what is
// cheap enough to spend on bridging. Not an economy, just an ordering:
// 100 diamond/emerald/ancient debris, 40 gold, 30 iron, 25 redstone,
// 20 lapis, 10 copper, 8 coal, 6 logs, 5 containers, 4 planks, 1 everything
// else solid, 0 for non-solid blocks.
double blockValue(const BlockTraits& traits);

// Cheapest carried block that can be placed: lowest blockValue, ties broken by
// id so the choice is deterministic. Empty string when nothing is placeable.
std::string cheapestBuildingBlock(const BlockRegistry& registry,
                                  const std::vector<std::string>& inventory);
