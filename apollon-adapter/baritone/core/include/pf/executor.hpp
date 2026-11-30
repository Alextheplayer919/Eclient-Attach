#pragma once

#include <string>
#include <vector>

#include "pf/blockpos.hpp"

// Everything that touches the game world goes through this interface: position,
// movement, looking, breaking, inventory. Implement it against whatever is
// actually driving the entity (script API, test harness, ...).
class BotExecutor {
public:
    virtual ~BotExecutor() = default;

    virtual BlockPos position() const = 0;

    // Advance at most one block toward the target. Returns true once the
    // executor is standing on it.
    virtual bool moveTo(const BlockPos& target) = 0;

    virtual void lookAt(const BlockPos& target) = 0;

    virtual void startBreak(const BlockPos& target) = 0;
    virtual void stopBreak() = 0;
    virtual bool isBreaking(const BlockPos& target) const = 0;

    // Advance the simulation one tick (physics, break progress, pickups).
    virtual void tick() = 0;

    virtual int countItems(const std::string& itemId) const = 0;
    virtual std::vector<BlockPos> itemPositions(const std::string& itemId) const = 0;

    // Optional: eye position for line-of-sight checks.
    virtual BlockPos eyePosition() const { return position().offset(0, 1, 0); }

    // Optional: place a block at `at`, clicked against the solid block
    // `against`. Return false when the executor cannot place blocks.
    virtual bool placeBlock(const BlockPos& /*at*/, const BlockPos& /*against*/) { return false; }

    // Optional: place a specific item id; defaults to the unspecified version.
    virtual bool placeBlock(const BlockPos& at, const BlockPos& against,
                            const std::string& /*itemId*/) {
        return placeBlock(at, against);
    }

    // Optional: item ids currently carried, used to pick the best tool.
    virtual std::vector<std::string> inventoryItems() const { return {}; }

    // Optional: move `count` of `itemId` into the container at `container`.
    // Return false when the executor cannot open or fill containers.
    virtual bool deposit(const BlockPos& /*container*/, const std::string& /*itemId*/,
                         int /*count*/) {
        return false;
    }
};
