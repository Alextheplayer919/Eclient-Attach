#include "pf/task.hpp"

#include "pf/raycast.hpp"
#include "pf/value.hpp"
#include "pf/toolinfo.hpp"

#include <algorithm>
#include <cmath>

namespace {

// Items that are solid, non-liquid blocks can be placed for bridging.
int availableBuildingBlocks(const TaskContext& ctx) {
    const BlockRegistry& registry = ctx.world.registry();
    int total = 0;
    for (const std::string& item : ctx.executor.inventoryItems()) {
        if (!registry.contains(item)) continue;  // tools and other non-block items
        const BlockTraits& traits = registry.traits(item);
        if (!traits.solid || traits.liquid) continue;
        total += ctx.executor.countItems(item);
    }
    return total;
}

int manhattan(const BlockPos& a, const BlockPos& b) {
    return std::abs(a.x - b.x) + std::abs(a.y - b.y) + std::abs(a.z - b.z);
}

}  // namespace

GetToBlockTask::GetToBlockTask(BlockPos target, double radius) : target_(target), radius_(radius) {}

void GetToBlockTask::reset() {
    path_.clear();
    placeAt_.clear();
    placeAgainst_.clear();
    index_ = 0;
    replans_ = 0;
    plans_ = 0;
    stuckTicks_ = 0;
    bridgingUnavailable_ = false;
}

bool GetToBlockTask::needsReplan(const BlockPos& pos) const {
    if (index_ == 0 || index_ > path_.size()) return true;
    return manhattan(pos, path_[index_ - 1]) > 2;
}

TaskState GetToBlockTask::tick(TaskContext& ctx) {
    const BlockPos pos = ctx.executor.position();
    if (pf_detail::distance(pos, target_) <= radius_) return TaskState::Success;

    const bool segmentDone = path_.empty() || index_ >= path_.size();
    const bool deviated = !segmentDone && needsReplan(pos);
    const bool stuck = stuckTicks_ > 40;

    if (segmentDone || deviated || stuck) {
        if ((deviated || stuck) && ++replans_ > 8) return TaskState::Failed;

        PathSettings settings = ctx.pathSettings;
        if (bridgingUnavailable_) settings.allowBridging = false;
        if (settings.maxPlacements < 0) settings.maxPlacements = availableBuildingBlocks(ctx);

        // Long treks are planned in segments: one bounded search per segment.
        const double remaining = pf_detail::distance(pos, target_);
        std::unique_ptr<Goal> goal;
        if (settings.segmentLength > 0 && remaining > settings.segmentLength) {
            const double scale = settings.segmentLength / remaining;
            const BlockPos waypoint{
                static_cast<int>(std::lround(pos.x + (target_.x - pos.x) * scale)),
                static_cast<int>(std::lround(pos.y + (target_.y - pos.y) * scale)),
                static_cast<int>(std::lround(pos.z + (target_.z - pos.z) * scale))};
            goal = std::make_unique<GoalNear>(waypoint, 2.0);
        } else {
            goal = std::make_unique<GoalNear>(target_, radius_);
        }

        PathFinder finder(ctx.world, settings);
        finder.setTerrainCost([&ctx](const BlockPos& p) { return ctx.world.stepCost(p); });
        const PathResult result = finder.compute(pos, *goal);
        ++plans_;
        if (!result.found) return TaskState::Failed;

        path_ = result.path;
        placeAt_ = result.placeAt;
        placeAgainst_ = result.placeAgainst;
        stuckTicks_ = 0;
        if (path_.size() <= 1) {
            path_.clear();
            return TaskState::Running;
        }
        index_ = 1;
    }

    if (index_ < path_.size()) {
        if (index_ < placeAt_.size() && placeAt_[index_]) {
            const std::string material =
                cheapestBuildingBlock(ctx.world.registry(), ctx.executor.inventoryItems());
            const bool placed = !material.empty() &&
                                ctx.executor.placeBlock(*placeAt_[index_], *placeAgainst_[index_],
                                                        material);
            if (!placed) {
                bridgingUnavailable_ = true;
                path_.clear();
                placeAt_.clear();
                placeAgainst_.clear();
                return TaskState::Running;
            }
        }
        if (ctx.executor.moveTo(path_[index_])) {
            ++index_;
            stuckTicks_ = 0;
        } else {
            ++stuckTicks_;
        }
    }
    if (index_ >= path_.size()) {
        path_.clear();
        placeAt_.clear();
        placeAgainst_.clear();
    }
    return TaskState::Running;
}

MineBlockTask::MineBlockTask(BlockPos target) : target_(target) {}

void MineBlockTask::reset() {
    phase_ = Phase::Approach;
    approach_.reset();
    ticks_ = 0;
    reach_ = 0.0;
    tightenStep_ = 0;
}

TaskState MineBlockTask::tick(TaskContext& ctx) {
    const BlockTraits& traits = ctx.world.traitsAt(target_);
    if (!traits.solid) {
        ctx.executor.stopBreak();
        return TaskState::Success;
    }
    if (reach_ <= 0.0) reach_ = ctx.reach;
    if (ctx.autoSelectTool) {
        const ToolInfo best = bestToolFor(traits, ctx.executor.inventoryItems());
        ctx.tool = best.type;
        ctx.toolLevel = best.tier;
    }
    if (!canHarvest(traits, ctx.toolLevel)) return TaskState::Failed;

    switch (phase_) {
        case Phase::Approach: {
            if (!approach_) approach_ = std::make_unique<GetToBlockTask>(target_, reach_);
            const TaskState state = approach_->tick(ctx);
            if (state == TaskState::Failed) return TaskState::Failed;
            if (state == TaskState::Success) {
                approach_.reset();
                if (hasLineOfSight(ctx.world, ctx.executor.eyePosition(), target_)) {
                    phase_ = Phase::Aim;
                } else if (tightenStep_ < 2) {
                    // Occluded: close in, and finally stand face-adjacent, which
                    // always has line of sight.
                    ++tightenStep_;
                    reach_ = tightenStep_ == 1 ? 1.5 : 1.0;
                } else {
                    return TaskState::Failed;
                }
            }
            return TaskState::Running;
        }
        case Phase::Aim:
            ctx.executor.lookAt(target_);
            phase_ = Phase::Break;
            return TaskState::Running;
        case Phase::Break:
            ctx.executor.lookAt(target_);
            if (!ctx.executor.isBreaking(target_)) ctx.executor.startBreak(target_);
            if (++ticks_ > 2400) {
                ctx.executor.stopBreak();
                return TaskState::Failed;
            }
            return TaskState::Running;
    }
    return TaskState::Running;
}

MineBlocksTask::MineBlocksTask(std::string blockId, int count, int radius)
    : blockId_(std::move(blockId)), count_(count), radius_(radius) {}

void MineBlocksTask::reset() {
    mined_ = 0;
    failures_ = 0;
    pending_.clear();
    current_.reset();
}

TaskState MineBlocksTask::tick(TaskContext& ctx) {
    if (mined_ >= count_) return TaskState::Success;

    if (!current_) {
        if (pending_.empty()) {
            std::vector<BlockPos> found = ctx.world.findBlocks(blockId_, ctx.executor.position(), radius_);
            if (found.empty()) return mined_ > 0 ? TaskState::Success : TaskState::Failed;

            const BlockPos origin = ctx.executor.position();
            std::sort(found.begin(), found.end(), [&origin](const BlockPos& a, const BlockPos& b) {
                return pf_detail::distance(origin, a) < pf_detail::distance(origin, b);
            });
            pending_.assign(found.begin(), found.end());
        }
        current_ = std::make_unique<MineBlockTask>(pending_.front());
        pending_.pop_front();
    }

    const TaskState state = current_->tick(ctx);
    if (state == TaskState::Success) {
        ++mined_;
        current_.reset();
    } else if (state == TaskState::Failed) {
        current_.reset();
        if (++failures_ > 16) return TaskState::Failed;
    }
    return TaskState::Running;
}

CollectItemsTask::CollectItemsTask(std::string itemId, int count)
    : itemId_(std::move(itemId)), count_(count) {}

void CollectItemsTask::reset() {
    idle_ = 0;
    approach_.reset();
}

TaskState CollectItemsTask::tick(TaskContext& ctx) {
    if (ctx.executor.countItems(itemId_) >= count_) return TaskState::Success;

    const std::vector<BlockPos> items = ctx.executor.itemPositions(itemId_);
    if (items.empty()) {
        if (++idle_ > 200) return TaskState::Success;
        return TaskState::Running;
    }
    idle_ = 0;

    const BlockPos pos = ctx.executor.position();
    BlockPos nearest = items.front();
    for (const BlockPos& item : items) {
        if (pf_detail::distance(pos, item) < pf_detail::distance(pos, nearest)) nearest = item;
    }

    if (!approach_ || nearest != approachTarget_) {
        approach_ = std::make_unique<GetToBlockTask>(nearest, 0.7);
        approachTarget_ = nearest;
    }
    if (approach_->tick(ctx) == TaskState::Failed) return TaskState::Failed;
    return TaskState::Running;
}

MineValuablesTask::MineValuablesTask(double minValue, int count, int radius)
    : minValue_(minValue), count_(count), radius_(radius) {}

void MineValuablesTask::reset() {
    mined_ = 0;
    failures_ = 0;
    pending_.clear();
    current_.reset();
}

TaskState MineValuablesTask::tick(TaskContext& ctx) {
    if (mined_ >= count_) return TaskState::Success;

    if (!current_) {
        if (pending_.empty()) {
            const BlockPos origin = ctx.executor.position();
            std::vector<BlockPos> found = ctx.world.findBlocksMatching(
                [this](const BlockTraits& traits) { return blockValue(traits) >= minValue_; },
                origin, radius_);
            if (found.empty()) return mined_ > 0 ? TaskState::Success : TaskState::Failed;

            std::sort(found.begin(), found.end(), [&](const BlockPos& a, const BlockPos& b) {
                const double valueA = blockValue(ctx.world.traitsAt(a));
                const double valueB = blockValue(ctx.world.traitsAt(b));
                if (valueA != valueB) return valueA > valueB;
                return pf_detail::distance(origin, a) < pf_detail::distance(origin, b);
            });
            pending_.assign(found.begin(), found.end());
        }
        current_ = std::make_unique<MineBlockTask>(pending_.front());
        pending_.pop_front();
    }

    const TaskState state = current_->tick(ctx);
    if (state == TaskState::Success) {
        ++mined_;
        current_.reset();
    } else if (state == TaskState::Failed) {
        current_.reset();
        if (++failures_ > 8) return TaskState::Failed;
    }
    return TaskState::Running;
}
