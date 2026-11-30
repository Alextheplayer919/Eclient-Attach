#pragma once

#include <deque>
#include <memory>

#include "pf/task.hpp"

// Runs tasks one after another; a failure stops the queue.
class TaskQueue {
public:
    void push(std::unique_ptr<Task> task) { tasks_.push_back(std::move(task)); }

    TaskState tick(TaskContext& ctx) {
        while (!tasks_.empty()) {
            const TaskState state = tasks_.front()->tick(ctx);
            if (state == TaskState::Running) return state;
            if (state == TaskState::Failed) return state;
            tasks_.pop_front();
        }
        return TaskState::Success;
    }

    bool empty() const { return tasks_.empty(); }
    std::size_t size() const { return tasks_.size(); }
    void clear() { tasks_.clear(); }

private:
    std::deque<std::unique_ptr<Task>> tasks_;
};
