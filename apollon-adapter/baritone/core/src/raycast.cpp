#include "pf/raycast.hpp"

#include <cmath>
#include <limits>

bool hasLineOfSight(const VoxelWorld& world, const BlockPos& from, const BlockPos& to) {
    if (from == to) return true;

    const double x = from.x + 0.5;
    const double y = from.y + 0.5;
    const double z = from.z + 0.5;
    const double tx = to.x + 0.5;
    const double ty = to.y + 0.5;
    const double tz = to.z + 0.5;

    const double dx = tx - x;
    const double dy = ty - y;
    const double dz = tz - z;

    const int stepX = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
    const int stepY = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
    const int stepZ = dz > 0 ? 1 : (dz < 0 ? -1 : 0);

    const double inf = std::numeric_limits<double>::infinity();
    const double tDeltaX = stepX != 0 ? std::abs(1.0 / dx) : inf;
    const double tDeltaY = stepY != 0 ? std::abs(1.0 / dy) : inf;
    const double tDeltaZ = stepZ != 0 ? std::abs(1.0 / dz) : inf;

    double tMaxX = stepX != 0 ? (stepX > 0 ? (from.x + 1 - x) : (from.x - x)) / dx : inf;
    double tMaxY = stepY != 0 ? (stepY > 0 ? (from.y + 1 - y) : (from.y - y)) / dy : inf;
    double tMaxZ = stepZ != 0 ? (stepZ > 0 ? (from.z + 1 - z) : (from.z - z)) / dz : inf;

    int cx = from.x;
    int cy = from.y;
    int cz = from.z;

    for (int guard = 0; guard < 1024; ++guard) {
        if (tMaxX < tMaxY && tMaxX < tMaxZ) {
            cx += stepX;
            tMaxX += tDeltaX;
        } else if (tMaxY < tMaxZ) {
            cy += stepY;
            tMaxY += tDeltaY;
        } else {
            cz += stepZ;
            tMaxZ += tDeltaZ;
        }

        if (cx == to.x && cy == to.y && cz == to.z) return true;
        if (world.isSolid({cx, cy, cz})) return false;
    }
    return true;
}
