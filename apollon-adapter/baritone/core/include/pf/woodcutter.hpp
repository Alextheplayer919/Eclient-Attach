#pragma once

#include <memory>
#include <string>

#include "pf/task.hpp"

// Chop `targetLogs` of one log type, pick the drops up, then walk to the nearest
// container and deposit them. Falls back to Success without depositing when no
// container is in range or the executor cannot deposit.
class WoodcutterTask : public Task {
public:
    WoodcutterTask(std::string logId, int targetLogs, int radius);

    void reset() override;
    TaskState tick(TaskContext& ctx) override;

    int mined() const { return mined_; }
    bool deposited() const { return deposited_; }

private:
    enum class Phase { Chop, Collect, Deposit };

    TaskState chop(TaskContext& ctx);
    TaskState collect(TaskContext& ctx);
    TaskState deposit(TaskContext& ctx);

    std::string logId_;
    int targetLogs_;
    int radius_;
    Phase phase_ = Phase::Chop;
    int mined_ = 0;
    int failures_ = 0;
    bool deposited_ = false;
    std::unique_ptr<MineBlockTask> mining_;
    std::unique_ptr<CollectItemsTask> collecting_;
    std::unique_ptr<GetToBlockTask> walking_;
    BlockPos container_;
    bool hasContainer_ = false;
};
