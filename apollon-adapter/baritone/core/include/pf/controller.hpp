#pragma once

#include <string>

#include "pf/command.hpp"
#include "pf/task.hpp"
#include "pf/taskqueue.hpp"

// Turns chat lines into queued tasks and runs them. Owns no world state: the
// caller ticks it and supplies the TaskContext.
class BotController {
public:
    // Executes one command line and returns the reply to show to the player.
    // The context is read (never advanced) so commands can account for what is
    // already carried.
    std::string handle(const std::string& line, const TaskContext& ctx);

    // Runs the queue; returns Success when idle, Failed when the current task
    // gave up.
    TaskState tick(TaskContext& ctx);

    std::string status(const TaskContext& ctx) const;

    bool enabled() const { return enabled_; }
    void setEnabled(bool value) { enabled_ = value; }
    bool idle() const { return queue_.empty(); }
    const std::string& label() const { return label_; }

private:
    TaskQueue queue_;
    bool enabled_ = true;
    std::string label_ = "idle";
};
