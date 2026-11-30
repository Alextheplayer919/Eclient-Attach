#include "pf/woodcutter.hpp"

#include "pf/storage.hpp"

WoodcutterTask::WoodcutterTask(std::string logId, int targetLogs, int radius)
    : logId_(std::move(logId)), targetLogs_(targetLogs), radius_(radius) {}

void WoodcutterTask::reset() {
    phase_ = Phase::Chop;
    mined_ = 0;
    failures_ = 0;
    deposited_ = false;
    mining_.reset();
    collecting_.reset();
    walking_.reset();
    hasContainer_ = false;
}

TaskState WoodcutterTask::tick(TaskContext& ctx) {
    switch (phase_) {
        case Phase::Chop: {
            const TaskState state = chop(ctx);
            if (state == TaskState::Success) phase_ = Phase::Collect;
            return state == TaskState::Failed ? TaskState::Failed : TaskState::Running;
        }
        case Phase::Collect: {
            const TaskState state = collect(ctx);
            if (state == TaskState::Success) phase_ = Phase::Deposit;
            return state == TaskState::Failed ? TaskState::Failed : TaskState::Running;
        }
        case Phase::Deposit:
            return deposit(ctx);
    }
    return TaskState::Running;
}

TaskState WoodcutterTask::chop(TaskContext& ctx) {
    if (mined_ >= targetLogs_) return TaskState::Success;

    if (!mining_) {
        const BlockPos origin = ctx.executor.position();
        const std::vector<BlockPos> logs = ctx.world.findBlocks(logId_, origin, radius_);
        if (logs.empty()) return TaskState::Success;

        BlockPos nearest = logs.front();
        for (const BlockPos& log : logs) {
            if (pf_detail::distance(origin, log) < pf_detail::distance(origin, nearest)) nearest = log;
        }
        mining_ = std::make_unique<MineBlockTask>(nearest);
    }

    const TaskState state = mining_->tick(ctx);
    if (state == TaskState::Success) {
        ++mined_;
        mining_.reset();
    } else if (state == TaskState::Failed) {
        mining_.reset();
        if (++failures_ > 8) return TaskState::Success;
    }
    return TaskState::Running;
}

TaskState WoodcutterTask::collect(TaskContext& ctx) {
    if (!collecting_) collecting_ = std::make_unique<CollectItemsTask>(logId_, targetLogs_);
    const TaskState state = collecting_->tick(ctx);
    if (state == TaskState::Failed) return TaskState::Success;  // keep chopping anyway
    return state;
}

TaskState WoodcutterTask::deposit(TaskContext& ctx) {
    if (!hasContainer_) {
        const BlockPos origin = ctx.executor.position();
        const std::vector<BlockPos> containers = ctx.world.findBlocksMatching(
            [](const BlockTraits& traits) { return isContainerBlock(traits.id); }, origin, radius_);
        if (containers.empty()) return TaskState::Success;

        container_ = containers.front();
        for (const BlockPos& candidate : containers) {
            if (pf_detail::distance(origin, candidate) < pf_detail::distance(origin, container_)) {
                container_ = candidate;
            }
        }
        hasContainer_ = true;
        walking_ = std::make_unique<GetToBlockTask>(container_, 1.5);
    }

    const TaskState state = walking_->tick(ctx);
    if (state == TaskState::Failed) return TaskState::Success;

    const int carried = ctx.executor.countItems(logId_);
    if (carried > 0) deposited_ = ctx.executor.deposit(container_, logId_, carried);
    return TaskState::Success;
}
