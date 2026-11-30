#pragma once

#include "pf/blockpos.hpp"
#include "pf/world.hpp"

// Voxel traversal between two block centres. Returns false when a solid block
// sits strictly between them; the start and end cells are not tested.
bool hasLineOfSight(const VoxelWorld& world, const BlockPos& from, const BlockPos& to);
