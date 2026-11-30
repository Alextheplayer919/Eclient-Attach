#include "pf/cache.hpp"

#include <algorithm>

namespace {
int floorDiv16(int value) {
    return value >= 0 ? value / 16 : -((-value + 15) / 16);
}
}  // namespace

CachingBlockSource::ChunkKey CachingBlockSource::chunkOf(const BlockPos& pos) {
    return {floorDiv16(pos.x), floorDiv16(pos.y), floorDiv16(pos.z)};
}

CachingBlockSource::CachingBlockSource(const BlockSource& inner, std::size_t maxChunks)
    : inner_(inner), maxChunks_(maxChunks == 0 ? 1 : maxChunks) {}

std::string CachingBlockSource::blockAt(const BlockPos& pos) const {
    const ChunkKey key = chunkOf(pos);

    const auto chunk = chunks_.find(key);
    if (chunk == chunks_.end()) {
        if (chunks_.size() >= maxChunks_ && !order_.empty()) {
            chunks_.erase(order_.front());
            order_.pop_front();
        }
        order_.push_back(key);
        std::string value = inner_.blockAt(pos);
        chunks_[key][pos] = value;
        ++misses_;
        return value;
    }

    const auto entry = chunk->second.find(pos);
    if (entry != chunk->second.end()) {
        ++hits_;
        return entry->second;
    }

    std::string value = inner_.blockAt(pos);
    chunk->second[pos] = value;
    ++misses_;
    return value;
}

void CachingBlockSource::invalidate(const BlockPos& pos) {
    const auto chunk = chunks_.find(chunkOf(pos));
    if (chunk != chunks_.end()) chunk->second.erase(pos);
}

void CachingBlockSource::invalidateChunk(const BlockPos& pos) {
    const ChunkKey key = chunkOf(pos);
    chunks_.erase(key);
    order_.erase(std::remove(order_.begin(), order_.end(), key), order_.end());
}

void CachingBlockSource::clear() {
    chunks_.clear();
    order_.clear();
}
