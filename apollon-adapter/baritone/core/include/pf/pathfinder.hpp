#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "pf/blockpos.hpp"
#include "pf/goal.hpp"
#include "pf/world.hpp"

struct PathSettings {
    double walkCost = 1.0;
    double diagonalCost = 1.4142135623730951;
    double ascendCost = 3.0;
    double descendCost = 1.5;
    double fallCostPerBlock = 0.3;
    int maxFall = 3;
    double placeCost = 4.0;   // bridging: place a block under the next cell
    bool allowBridging = true;
    // Building blocks available for bridging; -1 means unlimited. Paths that
    // would need more placements than this are not returned.
    int maxPlacements = -1;
    // Long paths are planned in segments of this length (blocks); 0 disables
    // segmented planning.
    int segmentLength = 24;
    double heuristicWeight = 1.0;  // > 1 trades optimality for speed
    std::size_t maxNodes = 200000;
};

struct PathResult {
    bool found = false;
    std::vector<BlockPos> path;  // start inclusive, goal inclusive
    // Parallel to `path`. Set when the step needs a block placed first; `at` is
    // the cell to fill, `against` a solid block to place against.
    std::vector<std::optional<BlockPos>> placeAt;
    std::vector<std::optional<BlockPos>> placeAgainst;
    double cost = 0.0;
    std::size_t nodesExpanded = 0;
};

// Return false to forbid a transition the built-in movement rules allowed.
using MoveFilter = std::function<bool(const BlockPos& from, const BlockPos& to)>;

// Extra cost for standing in a cell, e.g. 2.5 for soul sand, 0.6 for ice.
// Added on top of the base movement cost, so it can make the search prefer
// detours. Values above the geometric heuristic make the search non-admissible.
using TerrainCost = std::function<double(const BlockPos& pos)>;

class PathFinder {
public:
    explicit PathFinder(const VoxelWorld& world, PathSettings settings = {});

    void setMoveFilter(MoveFilter filter) { moveFilter_ = std::move(filter); }
    void setTerrainCost(TerrainCost cost) { terrainCost_ = std::move(cost); }

    PathResult compute(const BlockPos& start, const Goal& goal) const;

private:
    struct Neighbor {
        BlockPos pos;
        double cost = 0.0;
        bool places = false;
        BlockPos placeAt;
        BlockPos against;

        Neighbor(BlockPos pos_, double cost_) : pos(pos_), cost(cost_) {}
        Neighbor(BlockPos pos_, double cost_, bool places_, BlockPos at_, BlockPos against_)
            : pos(pos_), cost(cost_), places(places_), placeAt(at_), against(against_) {}
    };

    struct Placement {
        bool places = false;
        BlockPos at;
        BlockPos against;
    };

    std::vector<Neighbor> neighbours(const BlockPos& from) const;

    const VoxelWorld& world_;
    PathSettings settings_;
    MoveFilter moveFilter_;
    TerrainCost terrainCost_;
};
