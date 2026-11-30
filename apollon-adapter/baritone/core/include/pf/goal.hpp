#pragma once

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

#include "pf/blockpos.hpp"

class Goal {
public:
    virtual ~Goal() = default;

    virtual bool isEnd(const BlockPos& pos) const = 0;

    // Must never overestimate the true remaining cost for A* to stay optimal.
    virtual double heuristic(const BlockPos& pos) const = 0;
};

namespace pf_detail {

inline double distance(const BlockPos& a, const BlockPos& b) {
    const double dx = static_cast<double>(a.x - b.x);
    const double dy = static_cast<double>(a.y - b.y);
    const double dz = static_cast<double>(a.z - b.z);
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline double distanceXZ(const BlockPos& a, const BlockPos& b) {
    const double dx = static_cast<double>(a.x - b.x);
    const double dz = static_cast<double>(a.z - b.z);
    return std::sqrt(dx * dx + dz * dz);
}

}  // namespace pf_detail

class GoalBlock : public Goal {
public:
    explicit GoalBlock(BlockPos target) : target_(target) {}

    bool isEnd(const BlockPos& pos) const override { return pos == target_; }
    double heuristic(const BlockPos& pos) const override { return pf_detail::distance(pos, target_); }

private:
    BlockPos target_;
};

class GoalXZ : public Goal {
public:
    GoalXZ(int x, int z) : x_(x), z_(z) {}

    bool isEnd(const BlockPos& pos) const override { return pos.x == x_ && pos.z == z_; }
    double heuristic(const BlockPos& pos) const override {
        return pf_detail::distanceXZ(pos, BlockPos(x_, pos.y, z_));
    }

private:
    int x_;
    int z_;
};

class GoalNear : public Goal {
public:
    GoalNear(BlockPos center, double radius) : center_(center), radius_(radius) {}

    bool isEnd(const BlockPos& pos) const override {
        return pf_detail::distance(pos, center_) <= radius_;
    }
    double heuristic(const BlockPos& pos) const override {
        return std::max(0.0, pf_detail::distance(pos, center_) - radius_);
    }

private:
    BlockPos center_;
    double radius_;
};

// Satisfied when any child goal is satisfied.
class GoalAnyOf : public Goal {
public:
    void add(std::unique_ptr<Goal> goal) { goals_.push_back(std::move(goal)); }

    bool isEnd(const BlockPos& pos) const override {
        for (const auto& goal : goals_) {
            if (goal->isEnd(pos)) return true;
        }
        return false;
    }

    double heuristic(const BlockPos& pos) const override {
        double best = 0.0;
        bool first = true;
        for (const auto& goal : goals_) {
            const double value = goal->heuristic(pos);
            best = first ? value : std::min(best, value);
            first = false;
        }
        return best;
    }

private:
    std::vector<std::unique_ptr<Goal>> goals_;
};
