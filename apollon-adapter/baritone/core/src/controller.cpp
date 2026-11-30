#include "pf/controller.hpp"

#include <string>

#include "pf/woodcutter.hpp"

namespace {
constexpr int kMineRadius = 32;
constexpr int kChopRadius = 16;
constexpr int kValuableRadius = 32;
}  // namespace

std::string BotController::handle(const std::string& line, const TaskContext& ctx) {
    const Command command = parseCommand(line);
    switch (command.kind) {
        case Command::Kind::Help:
            return helpText();
        case Command::Kind::Status:
            return label_ + (enabled_ ? "" : " (paused)");
        case Command::Kind::On:
            enabled_ = true;
            return "bot enabled";
        case Command::Kind::Off:
            enabled_ = false;
            return "bot paused";
        case Command::Kind::Stop:
            queue_.clear();
            label_ = "idle";
            return "stopped";
        case Command::Kind::Mine: {
            const int carried = ctx.executor.countItems(command.blockId);
            queue_.push(std::make_unique<MineBlocksTask>(command.blockId, command.count, kMineRadius));
            queue_.push(std::make_unique<CollectItemsTask>(command.blockId, carried + command.count));
            label_ = "mine " + std::to_string(command.count) + "x " + command.blockId;
            return "queued " + label_;
        }
        case Command::Kind::Chop:
            queue_.push(std::make_unique<WoodcutterTask>(command.blockId, command.count, kChopRadius));
            label_ = "chop " + std::to_string(command.count) + "x " + command.blockId;
            return "queued " + label_;
        case Command::Kind::Valuable:
            queue_.push(std::make_unique<MineValuablesTask>(command.value, command.count, kValuableRadius));
            label_ = "mine " + std::to_string(command.count) + " blocks worth >= " +
                     std::to_string(static_cast<int>(command.value));
            return "queued " + label_;
        case Command::Kind::Goto:
            queue_.push(std::make_unique<GetToBlockTask>(command.target, 1.5));
            label_ = "goto " + std::to_string(command.target.x) + " " +
                     std::to_string(command.target.y) + " " + std::to_string(command.target.z);
            return "queued " + label_;
        case Command::Kind::Unknown:
            return "error: " + command.error + "\n" + helpText();
    }
    return "error: unhandled command";
}

TaskState BotController::tick(TaskContext& ctx) {
    if (!enabled_ || queue_.empty()) return TaskState::Success;

    const TaskState state = queue_.tick(ctx);
    if (state != TaskState::Running) label_ = "idle";
    return state;
}

std::string BotController::status(const TaskContext& ctx) const {
    const BlockPos pos = ctx.executor.position();
    return label_ + (enabled_ ? "" : " (paused)") + " at " + std::to_string(pos.x) + "," +
           std::to_string(pos.y) + "," + std::to_string(pos.z);
}
