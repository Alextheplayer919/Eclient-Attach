#include <cmath>
#include <cstdlib>
#include <iostream>
#include <unordered_set>
#include <vector>

#include "pf/pathfinder.hpp"

namespace {

int failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": "      \
                      << #cond << "\n";                                      \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

class GridWorld : public VoxelWorld {
public:
    explicit GridWorld(int radius) {
        for (int x = -radius; x <= radius; ++x) {
            for (int z = -radius; z <= radius; ++z) solid_.insert({x, -1, z});
        }
    }

    bool isSolid(const BlockPos& pos) const override { return solid_.count(pos) != 0; }

    void add(const BlockPos& pos) { solid_.insert(pos); }
    void remove(const BlockPos& pos) { solid_.erase(pos); }
    void addColumn(int x, int z, int height) {
        for (int y = 0; y < height; ++y) add({x, y, z});
    }

private:
    std::unordered_set<BlockPos> solid_;
};

bool legalPath(const VoxelWorld& world, const std::vector<BlockPos>& path, int maxFall) {
    if (path.empty()) return false;
    for (const auto& cell : path) {
        if (!world.canStand(cell)) return false;
    }
    for (std::size_t i = 1; i < path.size(); ++i) {
        const BlockPos& a = path[i - 1];
        const BlockPos& b = path[i];
        const int dx = b.x - a.x;
        const int dy = b.y - a.y;
        const int dz = b.z - a.z;
        if (std::abs(dx) > 1 || std::abs(dz) > 1) return false;
        if (dy > 1 || dy < -maxFall) return false;
        if (dx != 0 && dz != 0) {
            if (!world.isPassable(a.offset(dx, 0, 0)) || !world.isPassable(a.offset(0, 0, dz))) {
                return false;
            }
        }
    }
    return true;
}

void testStraightLine() {
    GridWorld world(16);
    PathFinder finder(world);
    const PathResult result = finder.compute({0, 0, 0}, GoalBlock({5, 0, 0}));

    CHECK(result.found);
    CHECK(!result.path.empty());
    CHECK(result.path.front() == BlockPos(0, 0, 0));
    CHECK(result.path.back() == BlockPos(5, 0, 0));
    CHECK(std::abs(result.cost - 5.0) < 1e-6);
    CHECK(legalPath(world, result.path, 3));
}

void testWallDetour() {
    GridWorld world(16);
    for (int z = -4; z <= 4; ++z) world.addColumn(3, z, 3);

    PathFinder finder(world);
    const PathResult result = finder.compute({0, 0, 0}, GoalBlock({6, 0, 0}));

    CHECK(result.found);
    CHECK(result.cost > 6.0);
    CHECK(result.path.back() == BlockPos(6, 0, 0));
    CHECK(legalPath(world, result.path, 3));
}

void testUnreachable() {
    GridWorld world(8);
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dz = -1; dz <= 1; ++dz) {
            if (dx == 0 && dz == 0) continue;
            world.addColumn(dx, dz, 3);
        }
    }

    PathFinder finder(world);
    const PathResult result = finder.compute({0, 0, 0}, GoalBlock({5, 0, 0}));

    CHECK(!result.found);
    CHECK(result.path.empty());
}

void testGoalNear() {
    GridWorld world(16);
    PathFinder finder(world);
    const PathResult result = finder.compute({0, 0, 0}, GoalNear({5, 0, 0}, 1.0));

    CHECK(result.found);
    CHECK(std::abs(result.path.back().x - 5) + std::abs(result.path.back().z) <= 1);
    CHECK(std::abs(result.cost - 4.0) < 1e-6);
    CHECK(legalPath(world, result.path, 3));
}

void testGoalXZ() {
    GridWorld world(16);
    PathFinder finder(world);
    const PathResult result = finder.compute({0, 0, 0}, GoalXZ(0, 3));

    CHECK(result.found);
    CHECK(result.path.back().x == 0 && result.path.back().z == 3);
    CHECK(legalPath(world, result.path, 3));
}

void testAscendStep() {
    GridWorld world(16);
    for (int x = 3; x <= 10; ++x) {
        for (int z = -5; z <= 5; ++z) world.add({x, 0, z});
    }

    PathFinder finder(world);
    const PathResult result = finder.compute({0, 0, 0}, GoalBlock({6, 1, 0}));

    CHECK(result.found);
    CHECK(result.path.back() == BlockPos(6, 1, 0));
    int maxY = 0;
    for (const auto& cell : result.path) maxY = std::max(maxY, cell.y);
    CHECK(maxY == 1);
    CHECK(result.cost > 6.0);
    CHECK(legalPath(world, result.path, 3));
}

void testFallToLedge() {
    GridWorld world(16);
    for (int x = 1; x <= 10; ++x) {
        for (int z = -5; z <= 5; ++z) {
            world.remove({x, -1, z});
            world.add({x, -3, z});
        }
    }

    PathFinder finder(world);
    const PathResult result = finder.compute({0, 0, 0}, GoalBlock({5, -2, 0}));

    CHECK(result.found);
    CHECK(result.path.back() == BlockPos(5, -2, 0));
    CHECK(legalPath(world, result.path, 3));
}

void testNoCornerCutting() {
    GridWorld world(8);
    world.addColumn(1, 0, 2);
    world.addColumn(0, 1, 2);

    PathFinder finder(world);
    const PathResult result = finder.compute({0, 0, 0}, GoalBlock({1, 0, 1}));

    CHECK(result.found);
    CHECK(result.path.size() > 2);
    CHECK(legalPath(world, result.path, 3));
}

void testMoveFilter() {
    GridWorld world(16);
    PathFinder finder(world);
    finder.setMoveFilter([](const BlockPos&, const BlockPos& to) { return to.y == 0; });
    const PathResult result = finder.compute({0, 0, 0}, GoalBlock({4, 0, 0}));

    CHECK(result.found);
    for (const auto& cell : result.path) CHECK(cell.y == 0);
}

void testWeightedHeuristicStillFound() {
    GridWorld world(16);
    for (int z = -6; z <= 6; ++z) world.addColumn(4, z, 3);

    PathSettings settings;
    settings.heuristicWeight = 2.0;
    PathFinder finder(world, settings);
    const PathResult result = finder.compute({0, 0, 0}, GoalBlock({8, 0, 0}));

    CHECK(result.found);
    CHECK(legalPath(world, result.path, 3));
}

}  // namespace

int main() {
    testStraightLine();
    testWallDetour();
    testUnreachable();
    testGoalNear();
    testGoalXZ();
    testAscendStep();
    testFallToLedge();
    testNoCornerCutting();
    testMoveFilter();
    testWeightedHeuristicStillFound();

    if (failures == 0) {
        std::cout << "all pathfinder tests passed\n";
        return 0;
    }
    std::cerr << failures << " check(s) failed\n";
    return 1;
}
