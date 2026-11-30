#pragma once

#include <string>

// True for blocks with an item container: chests, barrels, furnaces, hoppers,
// shulker boxes, and the other block actors that expose inventory slots.
bool isContainerBlock(const std::string& blockId);
