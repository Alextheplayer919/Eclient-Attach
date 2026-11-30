#pragma once

#include "pf/blockpos.hpp"

// Read-only view of the terrain the pathfinder plans over. Implementations may
// cache chunk data; the pathfinder calls these functions a lot.
class VoxelWorld {
public:
    virtual ~VoxelWorld() = default;

    virtual bool isSolid(const BlockPos& pos) const = 0;

    bool isPassable(const BlockPos& pos) const { return !isSolid(pos); }

    bool hasGround(const BlockPos& pos) const { return isSolid(pos.offset(0, -1, 0)); }

    // Standing requires two passable cells (feet and head) above solid ground.
    bool canStand(const BlockPos& pos) const {
        return isPassable(pos) && isPassable(pos.offset(0, 1, 0)) && hasGround(pos);
    }
};
