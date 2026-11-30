#pragma once

#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "pf/blockregistry.hpp"
#include "pf/executor.hpp"
#include "pf/pathfinder.hpp"

enum class TaskState { Running, Success, Failed };

struct TaskContext {
    BlockWorld& world;
    BotExecutor& executor;
    PathSettings pathSettings;
    ToolType tool = ToolType::Pickaxe;
    int toolLevel = 1;
    double reach = 4.0;  // arm's reach; breaking needs proximity, not adjacency
    bool autoSelectTool = true;  // choose tool from BotExecutor::inventoryItems()

    TaskContext(BlockWorld& world_, BotExecutor& executor_)
        : world(world_), executor(executor_) {}
};

class Task {
public:
    virtual ~Task() = default;
    virtual void reset() = 0;
    virtual TaskState tick(TaskContext& ctx) = 0;
};

// Walks to within `radius` of a target block.
class GetToBlockTask : public Task {
public:
    explicit GetToBlockTask(BlockPos target, double radius = 1.0);

    void reset() override;
    TaskState tick(TaskContext& ctx) override;

    // How many times the path was (re)planned; segmented planning increments
    // this once per segment.
    int plans() const { return plans_; }

private:
    bool needsReplan(const BlockPos& pos) const;

    BlockPos target_;
    double radius_;
    std::vector<BlockPos> path_;
    std::vector<std::optional<BlockPos>> placeAt_;
    std::vector<std::optional<BlockPos>> placeAgainst_;
    std::size_t index_ = 0;
    int replans_ = 0;
    int plans_ = 0;
    int stuckTicks_ = 0;
    bool bridgingUnavailable_ = false;
};

// Approach a block, look at it, break it, and confirm it is gone.
class MineBlockTask : public Task {
public:
    explicit MineBlockTask(BlockPos target);

    void reset() override;
    TaskState tick(TaskContext& ctx) override;

private:
    enum class Phase { Approach, Aim, Break };

    BlockPos target_;
    Phase phase_ = Phase::Approach;
    std::unique_ptr<GetToBlockTask> approach_;
    int ticks_ = 0;
    double reach_ = 0.0;
    int tightenStep_ = 0;
};

// Mine `count` blocks of one type inside `radius`, nearest first.
class MineBlocksTask : public Task {
public:
    MineBlocksTask(std::string blockId, int count, int radius);

    void reset() override;
    TaskState tick(TaskContext& ctx) override;

    int mined() const { return mined_; }

private:
    std::string blockId_;
    int count_;
    int radius_;
    int mined_ = 0;
    int failures_ = 0;
    std::deque<BlockPos> pending_;
    std::unique_ptr<MineBlockTask> current_;
};

// Mine the most valuable blocks in range, ignoring anything below `minValue`.
class MineValuablesTask : public Task {
public:
    MineValuablesTask(double minValue, int count, int radius);

    void reset() override;
    TaskState tick(TaskContext& ctx) override;

    int mined() const { return mined_; }

private:
    double minValue_;
    int count_;
    int radius_;
    int mined_ = 0;
    int failures_ = 0;
    std::deque<BlockPos> pending_;
    std::unique_ptr<MineBlockTask> current_;
};

// Walk over dropped items until `count` of them are in the inventory.
class CollectItemsTask : public Task {
public:
    CollectItemsTask(std::string itemId, int count);

    void reset() override;
    TaskState tick(TaskContext& ctx) override;

private:
    std::string itemId_;
    int count_;
    int idle_ = 0;
    std::unique_ptr<GetToBlockTask> approach_;
    BlockPos approachTarget_;
};
