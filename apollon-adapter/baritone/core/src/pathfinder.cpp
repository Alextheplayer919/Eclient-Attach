#include "pf/pathfinder.hpp"

#include <algorithm>
#include <queue>
#include <unordered_map>
#include <unordered_set>

namespace {

struct OpenEntry {
    double f;
    double g;
    int used;
    BlockPos pos;
};

// Search state: position plus how many blocks have been placed to get here.
struct NodeKey {
    BlockPos pos;
    int used;

    bool operator==(const NodeKey& other) const { return pos == other.pos && used == other.used; }
};

struct NodeKeyHash {
    std::size_t operator()(const NodeKey& key) const {
        return std::hash<BlockPos>{}(key.pos) * 1315423911u + static_cast<std::size_t>(key.used);
    }
};

struct OpenCompare {
    bool operator()(const OpenEntry& a, const OpenEntry& b) const { return a.f > b.f; }
};

// A solid block face-adjacent to `fill` that a new block can be placed against.
bool findSupport(const VoxelWorld& world, const BlockPos& fill, int dx, int dz, BlockPos& support) {
    const BlockPos candidates[5] = {
        fill.offset(-dx, 0, -dz),  // the block under our feet
        fill.offset(1, 0, 0),
        fill.offset(-1, 0, 0),
        fill.offset(0, 0, 1),
        fill.offset(0, 0, -1),
    };
    for (const BlockPos& candidate : candidates) {
        if (world.isSolid(candidate)) {
            support = candidate;
            return true;
        }
    }
    return false;
}

}  // namespace

PathFinder::PathFinder(const VoxelWorld& world, PathSettings settings)
    : world_(world), settings_(settings) {}

std::vector<PathFinder::Neighbor> PathFinder::neighbours(const BlockPos& from) const {
    std::vector<Neighbor> moves;
    const VoxelWorld& world = world_;

    static const int directions[8][2] = {
        {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1},
    };

    const auto groundCost = [this](const BlockPos& pos) {
        return terrainCost_ ? terrainCost_(pos) : 0.0;
    };

    for (const auto& direction : directions) {
        const int dx = direction[0];
        const int dz = direction[1];
        const bool diagonal = dx != 0 && dz != 0;
        const double flatCost = diagonal ? settings_.diagonalCost : settings_.walkCost;

        if (diagonal && !(world.isPassable(from.offset(dx, 0, 0)) &&
                          world.isPassable(from.offset(0, 0, dz)))) {
            continue;
        }

        const BlockPos level = from.offset(dx, 0, dz);
        if (world.canStand(level)) {
            moves.push_back({level, flatCost + groundCost(level)});
        } else if (settings_.allowBridging && !diagonal && world.isPassable(level) &&
                   world.isPassable(level.offset(0, 1, 0))) {
            // Gap in the floor: place a block under the next cell and step onto it.
            const BlockPos fill = level.offset(0, -1, 0);
            BlockPos support;
            if (world.isPassable(fill) && findSupport(world, fill, dx, dz, support)) {
                moves.emplace_back(level, flatCost + settings_.placeCost + groundCost(level), true,
                                   fill, support);
            }
        }

        const BlockPos up = from.offset(dx, 1, dz);
        if (world.canStand(up)) {
            moves.push_back({up, flatCost + settings_.ascendCost + groundCost(up)});
        }

        for (int drop = 1; drop <= settings_.maxFall; ++drop) {
            if (!world.isPassable(from.offset(dx, -drop, dz))) break;
            const BlockPos down = from.offset(dx, -drop, dz);
            if (!world.canStand(down)) continue;
            moves.push_back({down, flatCost + settings_.descendCost +
                                       settings_.fallCostPerBlock * static_cast<double>(drop - 1) +
                                       groundCost(down)});
            break;
        }
    }
    return moves;
}

PathResult PathFinder::compute(const BlockPos& start, const Goal& goal) const {
    PathResult result;

    std::priority_queue<OpenEntry, std::vector<OpenEntry>, OpenCompare> open;
    std::unordered_map<NodeKey, double, NodeKeyHash> bestG;
    std::unordered_map<NodeKey, NodeKey, NodeKeyHash> parent;
    std::unordered_map<NodeKey, Placement, NodeKeyHash> arrival;
    std::unordered_set<NodeKey, NodeKeyHash> closed;

    const NodeKey startKey{start, 0};
    bestG.emplace(startKey, 0.0);
    open.push({settings_.heuristicWeight * goal.heuristic(start), 0.0, 0, start});

    while (!open.empty()) {
        const OpenEntry current = open.top();
        open.pop();

        const NodeKey key{current.pos, current.used};
        if (closed.count(key) != 0) continue;
        const auto known = bestG.find(key);
        if (known == bestG.end() || current.g > known->second + 1e-9) continue;

        closed.insert(key);
        ++result.nodesExpanded;

        if (goal.isEnd(current.pos)) {
            result.found = true;
            result.cost = current.g;

            std::vector<BlockPos> reversed;
            std::vector<Placement> reversedPlacements;
            for (NodeKey at = key;;) {
                reversed.push_back(at.pos);
                const auto link = parent.find(at);
                if (link == parent.end()) break;
                const auto placement = arrival.find(at);
                reversedPlacements.push_back(placement == arrival.end() ? Placement{} : placement->second);
                at = link->second;
            }
            std::reverse(reversed.begin(), reversed.end());
            std::reverse(reversedPlacements.begin(), reversedPlacements.end());

            result.path = std::move(reversed);
            result.placeAt.assign(result.path.size(), std::nullopt);
            result.placeAgainst.assign(result.path.size(), std::nullopt);
            for (std::size_t i = 0; i < reversedPlacements.size(); ++i) {
                if (!reversedPlacements[i].places) continue;
                result.placeAt[i + 1] = reversedPlacements[i].at;
                result.placeAgainst[i + 1] = reversedPlacements[i].against;
            }
            return result;
        }

        if (result.nodesExpanded >= settings_.maxNodes) break;

        for (const Neighbor& move : neighbours(current.pos)) {
            const int used = current.used + (move.places ? 1 : 0);
            if (settings_.maxPlacements >= 0 && used > settings_.maxPlacements) continue;

            const NodeKey next{move.pos, used};
            if (closed.count(next) != 0) continue;
            if (moveFilter_ && !moveFilter_(current.pos, next.pos)) continue;

            const double g = current.g + move.cost;
            const auto existing = bestG.find(next);
            if (existing != bestG.end() && g >= existing->second - 1e-9) continue;

            bestG[next] = g;
            parent[next] = key;
            arrival[next] = {move.places, move.placeAt, move.against};
            open.push({g + settings_.heuristicWeight * goal.heuristic(next.pos), g, used, next.pos});
        }
    }
    return result;
}
