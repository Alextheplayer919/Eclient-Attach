#pragma once

#include <cstddef>
#include <functional>

struct BlockPos {
    int x = 0;
    int y = 0;
    int z = 0;

    BlockPos() = default;
    BlockPos(int x, int y, int z) : x(x), y(y), z(z) {}

    BlockPos offset(int dx, int dy, int dz) const { return {x + dx, y + dy, z + dz}; }

    bool operator==(const BlockPos& other) const { return x == other.x && y == other.y && z == other.z; }
    bool operator!=(const BlockPos& other) const { return !(*this == other); }
};

namespace std {
template <>
struct hash<BlockPos> {
    size_t operator()(const BlockPos& pos) const noexcept {
        size_t h = static_cast<size_t>(static_cast<unsigned int>(pos.x)) * 0x9E3779B97F4A7C15ull;
        h ^= static_cast<size_t>(static_cast<unsigned int>(pos.y)) * 0xC2B2AE3D27D4EB4Full + (h << 6) + (h >> 2);
        h ^= static_cast<size_t>(static_cast<unsigned int>(pos.z)) * 0x165667B19E3779F9ull + (h << 6) + (h >> 2);
        return h;
    }
};
}  // namespace std
