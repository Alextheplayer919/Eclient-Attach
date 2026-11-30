#pragma once

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "pf/blockinfo.hpp"
#include "pf/blockinfer.hpp"
#include "pf/blockpos.hpp"
#include "pf/world.hpp"

class BlockRegistry {
public:
    BlockRegistry();

    const BlockTraits& traits(const std::string& id) const;
    // True only for ids the registry knows explicitly; traits() would otherwise
    // fall back to name inference, which guesses "solid" for unknown ids.
    bool contains(const std::string& id) const;
    void define(const BlockTraits& traits);

private:
    std::unordered_map<std::string, BlockTraits> table_;
    mutable BlockTraits unknown_;
};

// Source of block identifiers for a position. This is the only place the game
// is consulted; everything above it works on names and traits.
class BlockSource {
public:
    virtual ~BlockSource() = default;
    virtual std::string blockAt(const BlockPos& pos) const = 0;
};

class BlockWorld : public VoxelWorld {
public:
    BlockWorld(const BlockSource& source, const BlockRegistry& registry);

    bool isSolid(const BlockPos& pos) const override;
    const BlockTraits& traitsAt(const BlockPos& pos) const;
    const BlockRegistry& registry() const { return registry_; }

    // Brute-force cube scan. Fine for a task radius of a few dozen blocks; a
    // client with chunk access would index blocks per chunk instead.
    std::vector<BlockPos> findBlocks(const std::string& id, const BlockPos& center, int radius) const;
    std::vector<BlockPos> findBlocksMatching(const std::function<bool(const BlockTraits&)>& pred,
                                             const BlockPos& center, int radius) const;

    // Extra path cost for standing in this cell: hazardous cells are heavily
    // penalised, slow blocks cost more, ice costs less.
    double stepCost(const BlockPos& pos) const;

private:
    const BlockSource& source_;
    const BlockRegistry& registry_;
};
