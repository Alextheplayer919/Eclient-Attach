#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <unordered_map>

#include "pf/blockregistry.hpp"

// Chunk-granular cache in front of a BlockSource. Evicts the oldest chunk once
// `maxChunks` are held; call invalidate() when a block changes.
class CachingBlockSource : public BlockSource {
public:
    explicit CachingBlockSource(const BlockSource& inner, std::size_t maxChunks = 64);

    std::string blockAt(const BlockPos& pos) const override;

    void invalidate(const BlockPos& pos);
    void invalidateChunk(const BlockPos& pos);
    void clear();

    std::size_t hits() const { return hits_; }
    std::size_t misses() const { return misses_; }

private:
    struct ChunkKey {
        int x;
        int y;
        int z;
        bool operator==(const ChunkKey& other) const {
            return x == other.x && y == other.y && z == other.z;
        }
    };

    struct ChunkKeyHash {
        std::size_t operator()(const ChunkKey& key) const {
            return (static_cast<std::size_t>(static_cast<unsigned int>(key.x)) * 73856093u) ^
                   (static_cast<std::size_t>(static_cast<unsigned int>(key.y)) * 19349663u) ^
                   (static_cast<std::size_t>(static_cast<unsigned int>(key.z)) * 83492791u);
        }
    };

    static ChunkKey chunkOf(const BlockPos& pos);

    const BlockSource& inner_;
    std::size_t maxChunks_;
    mutable std::unordered_map<ChunkKey, std::unordered_map<BlockPos, std::string>, ChunkKeyHash> chunks_;
    mutable std::deque<ChunkKey> order_;
    mutable std::size_t hits_ = 0;
    mutable std::size_t misses_ = 0;
};
