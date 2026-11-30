#include <cmath>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "pf/blockinfer.hpp"
#include "pf/blockregistry.hpp"
#include "pf/cache.hpp"
#include "pf/raycast.hpp"
#include "pf/storage.hpp"
#include "pf/taskqueue.hpp"
#include "pf/command.hpp"
#include "pf/controller.hpp"
#include "pf/value.hpp"
#include "pf/woodcutter.hpp"
#include "pf/toolinfo.hpp"
#include "pf/executor.hpp"
#include "pf/task.hpp"

namespace {

int failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": "      \
                      << #cond << "\n";                                      \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

class FakeWorld : public BlockSource {
public:
    std::string blockAt(const BlockPos& pos) const override {
        const auto it = blocks.find(pos);
        return it == blocks.end() ? "minecraft:air" : it->second;
    }

    void set(const BlockPos& pos, const std::string& id) {
        if (id == "minecraft:air") {
            blocks.erase(pos);
        } else {
            blocks[pos] = id;
        }
    }

    void fillGround(int radius, const std::string& id) {
        for (int x = -radius; x <= radius; ++x) {
            for (int z = -radius; z <= radius; ++z) set({x, -1, z}, id);
        }
    }

    std::unordered_map<BlockPos, std::string> blocks;
};

class FakeExecutor : public BotExecutor {
public:
    FakeExecutor(FakeWorld& world, const BlockRegistry& registry)
        : world_(world), registry_(registry) {}

    BlockPos position() const override { return pos_; }
    void setPosition(BlockPos pos) { pos_ = pos; }
    void give(const std::string& itemId) { inventory_[itemId]++; }

    bool moveTo(const BlockPos& target) override {
        if (pos_ != target) {
            if (pos_.x != target.x) pos_.x += target.x > pos_.x ? 1 : -1;
            if (pos_.z != target.z) pos_.z += target.z > pos_.z ? 1 : -1;
            if (pos_.x == target.x && pos_.z == target.z && pos_.y != target.y) {
                pos_.y += target.y > pos_.y ? 1 : -1;
            }
            visited_.push_back(pos_);
        }
        return pos_ == target;
    }

    void lookAt(const BlockPos&) override {}

    void startBreak(const BlockPos& target) override {
        breaking_ = target;
        hasBreaking_ = true;
        breakTicks_ = 0;
    }

    void stopBreak() override {
        hasBreaking_ = false;
        breakTicks_ = 0;
    }

    bool isBreaking(const BlockPos& target) const override {
        return hasBreaking_ && breaking_ == target;
    }

    void tick() override {
        if (hasBreaking_) {
            const std::string id = world_.blockAt(breaking_);
            const BlockTraits& traits = registry_.traits(id);
            const ToolInfo tool = bestToolFor(traits, inventoryItems());
            ++breakTicks_;
            if (!canHarvest(traits, tool.tier)) {
                breakTicks_ = 0;
            } else if (breakTicks_ * 0.05 >= breakSeconds(traits, tool.type, tool.tier)) {
                world_.set(breaking_, "minecraft:air");
                BlockPos drop = breaking_;
                while (drop.y > -20 &&
                       !registry_.traits(world_.blockAt(drop.offset(0, -1, 0))).solid) {
                    drop.y -= 1;
                }
                items_.push_back({drop, id});
                hasBreaking_ = false;
                breakTicks_ = 0;
            }
        }
        for (auto it = items_.begin(); it != items_.end();) {
            if (manhattan(pos_, it->first) <= 1) {
                inventory_[it->second]++;
                it = items_.erase(it);
            } else {
                ++it;
            }
        }
    }

    int countItems(const std::string& itemId) const override {
        const auto it = inventory_.find(itemId);
        return it == inventory_.end() ? 0 : it->second;
    }

    std::vector<BlockPos> itemPositions(const std::string& itemId) const override {
        std::vector<BlockPos> out;
        for (const auto& item : items_) {
            if (item.second == itemId) out.push_back(item.first);
        }
        return out;
    }

    std::vector<std::string> inventoryItems() const override {
        std::vector<std::string> out;
        for (const auto& entry : inventory_) out.push_back(entry.first);
        return out;
    }

    bool deposit(const BlockPos& container, const std::string& itemId, int count) override {
        const int have = countItems(itemId);
        if (have < count) return false;
        inventory_[itemId] -= count;
        if (inventory_[itemId] <= 0) inventory_.erase(itemId);
        deposits_[itemId] += count;
        lastDeposit_ = container;
        return true;
    }

    int deposited(const std::string& itemId) const {
        const auto it = deposits_.find(itemId);
        return it == deposits_.end() ? 0 : it->second;
    }

    BlockPos lastDeposit() const { return lastDeposit_; }

    bool placeBlock(const BlockPos& at, const BlockPos& against,
                    const std::string& itemId) override {
        const BlockTraits& target = registry_.traits(world_.blockAt(at));
        const BlockTraits& support = registry_.traits(world_.blockAt(against));
        if (target.solid || !support.solid) return false;

        auto it = inventory_.find(itemId);
        if (it == inventory_.end() || it->second <= 0) return false;

        world_.set(at, itemId);
        if (--it->second <= 0) inventory_.erase(it);
        placements_.push_back(at);
        usedMaterials_.push_back(itemId);
        return true;
    }

    const std::vector<std::string>& usedMaterials() const { return usedMaterials_; }

    const std::vector<BlockPos>& placements() const { return placements_; }

    bool visitedContains(const BlockPos& pos) const {
        for (const auto& cell : visited_) {
            if (cell == pos) return true;
        }
        return false;
    }

private:
    static int manhattan(const BlockPos& a, const BlockPos& b) {
        return std::abs(a.x - b.x) + std::abs(a.y - b.y) + std::abs(a.z - b.z);
    }

    FakeWorld& world_;
    const BlockRegistry& registry_;
    BlockPos pos_;
    std::vector<std::pair<BlockPos, std::string>> items_;
    std::map<std::string, int> inventory_;
    std::map<std::string, int> deposits_;
    std::vector<BlockPos> visited_;
    std::vector<BlockPos> placements_;
    std::vector<std::string> usedMaterials_;
    BlockPos breaking_;
    BlockPos lastDeposit_;
    bool hasBreaking_ = false;
    int breakTicks_ = 0;
};

TaskState run(Task& task, TaskContext& ctx, int maxTicks = 20000) {
    task.reset();
    for (int i = 0; i < maxTicks; ++i) {
        const TaskState state = task.tick(ctx);
        if (state != TaskState::Running) return state;
        ctx.executor.tick();
    }
    return TaskState::Running;
}

void testBreakMath() {
    BlockRegistry registry;
    CHECK(std::abs(breakSeconds(registry.traits("minecraft:stone"), ToolType::None, 0) - 7.5) < 1e-9);
    CHECK(std::abs(breakSeconds(registry.traits("minecraft:stone"), ToolType::Pickaxe, 1) - 1.125) < 1e-9);
    CHECK(std::abs(breakSeconds(registry.traits("minecraft:oak_log"), ToolType::Axe, 1) - 1.5) < 1e-9);
    CHECK(std::abs(breakSeconds(registry.traits("minecraft:obsidian"), ToolType::Pickaxe, 4) - 6.5625) < 1e-9);
    CHECK(std::isinf(breakSeconds(registry.traits("minecraft:bedrock"), ToolType::Pickaxe, 5)));
    CHECK(!canHarvest(registry.traits("minecraft:obsidian"), 1));
    CHECK(!canHarvest(registry.traits("minecraft:obsidian"), 3));
    CHECK(canHarvest(registry.traits("minecraft:obsidian"), 4));
    CHECK(registry.traits("minecraft:lava").hazardous);
    CHECK(registry.traits("minecraft:oak_log").log);
}

void testTraitsAndStepCost() {
    BlockRegistry registry;
    FakeWorld world;
    BlockWorld blockWorld(world, registry);

    world.set({0, 0, 0}, "minecraft:soul_sand");
    world.set({1, 0, 0}, "minecraft:ice");
    world.set({2, 0, 0}, "minecraft:lava");
    world.set({3, 0, 0}, "minecraft:stone");

    CHECK(blockWorld.stepCost({0, 0, 0}) > 1.0);
    CHECK(blockWorld.stepCost({1, 0, 0}) < 0.0);
    CHECK(blockWorld.stepCost({2, 0, 0}) >= 100.0);
    CHECK(std::abs(blockWorld.stepCost({3, 0, 0})) < 1e-9);
    CHECK(!blockWorld.isSolid({2, 0, 0}));
    CHECK(blockWorld.isSolid({3, 0, 0}));
    CHECK(!blockWorld.traitsAt({9, 9, 9}).solid);
}

void testNameInference() {
    BlockRegistry registry;

    const BlockTraits log = inferBlockTraits("minecraft:stripped_spruce_log");
    CHECK(log.log);
    CHECK(std::abs(log.hardness - 2.0) < 1e-9);
    CHECK(log.tool == ToolType::Axe);

    const BlockTraits deepOre = inferBlockTraits("minecraft:deepslate_gold_ore");
    CHECK(std::abs(deepOre.hardness - 4.5) < 1e-9);
    CHECK(deepOre.harvestLevel == 2);
    CHECK(deepOre.tool == ToolType::Pickaxe);

    const BlockTraits coalOre = inferBlockTraits("minecraft:deepslate_coal_ore");
    CHECK(std::abs(coalOre.hardness - 4.5) < 1e-9);
    CHECK(coalOre.harvestLevel == 0);

    const BlockTraits leaves = inferBlockTraits("minecraft:oak_leaves");
    CHECK(leaves.solid);
    CHECK(std::abs(leaves.hardness - 0.2) < 1e-9);

    const BlockTraits water = inferBlockTraits("minecraft:water");
    CHECK(water.liquid);
    CHECK(!water.solid);

    const BlockTraits lava = inferBlockTraits("minecraft:lava");
    CHECK(lava.liquid);
    CHECK(lava.hazardous);

    const BlockTraits sandstone = inferBlockTraits("minecraft:red_sandstone");
    CHECK(sandstone.tool == ToolType::Pickaxe);

    const BlockTraits ironBlock = inferBlockTraits("minecraft:iron_block");
    CHECK(ironBlock.harvestLevel == 1);
    CHECK(std::abs(ironBlock.hardness - 5.0) < 1e-9);

    const BlockTraits torch = inferBlockTraits("minecraft:torch");
    CHECK(!torch.solid);
    CHECK(torch.replaceable);

    const BlockTraits unknown = inferBlockTraits("minecraft:some_future_block");
    CHECK(unknown.solid);
    CHECK(std::abs(unknown.hardness - 1.0) < 1e-9);

    // Registry falls back to inference for ids it does not curate.
    const BlockTraits viaRegistry = registry.traits("minecraft:deepslate_coal_ore");
    CHECK(std::abs(viaRegistry.hardness - 4.5) < 1e-9);
    const BlockTraits curated = registry.traits("minecraft:obsidian");
    CHECK(std::abs(curated.hardness - 35.0) < 1e-9);
    CHECK(curated.harvestLevel == 4);
    CHECK(std::abs(registry.traits("minecraft:stone").hardness - 1.5) < 1e-9);
    CHECK(registry.traits("minecraft:iron_ore").harvestLevel == 2);
    CHECK(registry.traits("minecraft:sand").tool == ToolType::Shovel);
    CHECK(!registry.traits("minecraft:water").solid);
    CHECK(std::abs(registry.traits("minecraft:soul_sand").walkMultiplier - 0.4) < 1e-9);
}

void testToolsAndContainers() {
    const ToolInfo diamondPick = toolInfoFor("minecraft:diamond_pickaxe");
    CHECK(diamondPick.known);
    CHECK(diamondPick.type == ToolType::Pickaxe);
    CHECK(diamondPick.tier == 4);

    const ToolInfo netheriteAxe = toolInfoFor("minecraft:netherite_axe");
    CHECK(netheriteAxe.known);
    CHECK(netheriteAxe.type == ToolType::Axe);
    CHECK(netheriteAxe.tier == 5);

    const ToolInfo copperPick = toolInfoFor("minecraft:copper_pickaxe");
    CHECK(copperPick.known);
    CHECK(copperPick.tier == 2);

    CHECK(toolInfoFor("minecraft:shears").type == ToolType::Shears);
    CHECK(!toolInfoFor("minecraft:is_axe").known);
    CHECK(!toolInfoFor("minecraft:dirt").known);

    BlockRegistry registry;
    const BlockTraits obsidian = registry.traits("minecraft:obsidian");
    const BlockTraits log = registry.traits("minecraft:oak_log");
    const BlockTraits stone = registry.traits("minecraft:stone");

    // Wooden pickaxe cannot harvest obsidian, so the hand is all that is left.
    const ToolInfo hopeless = bestToolFor(obsidian, {"minecraft:wooden_pickaxe"});
    CHECK(!hopeless.known);
    CHECK(hopeless.tier == 0);

    const ToolInfo diamond = bestToolFor(
        obsidian, {"minecraft:wooden_pickaxe", "minecraft:diamond_pickaxe"});
    CHECK(diamond.known);
    CHECK(diamond.tier == 4);

    const ToolInfo axe = bestToolFor(log, {"minecraft:diamond_pickaxe", "minecraft:iron_axe"});
    CHECK(axe.type == ToolType::Axe);
    CHECK(axe.tier == 3);

    const ToolInfo pick = bestToolFor(stone, {"minecraft:wooden_axe", "minecraft:iron_pickaxe"});
    CHECK(pick.type == ToolType::Pickaxe);
    CHECK(pick.tier == 3);

    CHECK(isContainerBlock("minecraft:chest"));
    CHECK(isContainerBlock("minecraft:barrel"));
    CHECK(isContainerBlock("minecraft:cyan_shulker_box"));
    CHECK(isContainerBlock("minecraft:blast_furnace"));
    CHECK(!isContainerBlock("minecraft:stone"));
    CHECK(!isContainerBlock("minecraft:crafting_table"));
}

void testWalkAroundLava() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    world.set({2, 0, 0}, "minecraft:lava");

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});

    BlockWorld blockWorld(world, registry);
    TaskContext ctx{blockWorld, executor};

    GetToBlockTask task({4, 0, 0}, 0.5);
    CHECK(run(task, ctx) == TaskState::Success);
    CHECK(!executor.visitedContains({2, 0, 0}));
}

void testMineSingleLog() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    world.set({2, 0, 0}, "minecraft:oak_log");

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:wooden_axe");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx{blockWorld, executor};
    ctx.tool = ToolType::Axe;
    ctx.toolLevel = 1;

    MineBlockTask task({2, 0, 0});
    CHECK(run(task, ctx) == TaskState::Success);
    CHECK(world.blockAt({2, 0, 0}) == "minecraft:air");
    CHECK(executor.itemPositions("minecraft:oak_log").size() == 1);

    CollectItemsTask collecting("minecraft:oak_log", 1);
    CHECK(run(collecting, ctx) == TaskState::Success);
    CHECK(executor.countItems("minecraft:oak_log") == 1);
}

void testMineTreeAndCollect() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    for (int y = 0; y < 3; ++y) world.set({4, y, 0}, "minecraft:oak_log");
    for (int x = 3; x <= 5; ++x) {
        for (int z = -1; z <= 1; ++z) world.set({x, 3, z}, "minecraft:oak_leaves");
    }

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:wooden_axe");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx{blockWorld, executor};
    ctx.tool = ToolType::Axe;
    ctx.toolLevel = 1;

    MineBlocksTask mining("minecraft:oak_log", 3, 16);
    CHECK(run(mining, ctx) == TaskState::Success);
    CHECK(mining.mined() == 3);
    CHECK(blockWorld.findBlocks("minecraft:oak_log", {4, 0, 0}, 6).empty());

    CollectItemsTask collecting("minecraft:oak_log", 3);
    CHECK(run(collecting, ctx) == TaskState::Success);
    CHECK(executor.countItems("minecraft:oak_log") == 3);
}

void testObsidianNeedsDiamond() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    world.set({2, 0, 0}, "minecraft:obsidian");

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:wooden_pickaxe");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx{blockWorld, executor};
    ctx.tool = ToolType::Pickaxe;
    ctx.toolLevel = 1;

    MineBlockTask task({2, 0, 0});
    CHECK(run(task, ctx) == TaskState::Failed);
    CHECK(world.blockAt({2, 0, 0}) == "minecraft:obsidian");
}

void testMissingBlockFails() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});

    BlockWorld blockWorld(world, registry);
    TaskContext ctx{blockWorld, executor};

    MineBlocksTask task("minecraft:diamond_ore", 1, 8);
    CHECK(run(task, ctx) == TaskState::Failed);
}


void testAutoToolSelection() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    world.set({2, 0, 0}, "minecraft:obsidian");

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:diamond_pickaxe");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);

    MineBlockTask task({2, 0, 0});
    CHECK(run(task, ctx) == TaskState::Success);
    CHECK(world.blockAt({2, 0, 0}) == "minecraft:air");
    CHECK(ctx.toolLevel == 4);
}

void testWoodcutter() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    for (int y = 0; y < 3; ++y) world.set({4, y, 0}, "minecraft:oak_log");
    for (int y = 0; y < 2; ++y) world.set({-3, y, 2}, "minecraft:oak_log");
    world.set({0, 0, 4}, "minecraft:chest");

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:iron_axe");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);

    WoodcutterTask task("minecraft:oak_log", 4, 16);
    CHECK(run(task, ctx) == TaskState::Success);
    CHECK(task.mined() >= 4);
    CHECK(task.deposited());
    CHECK(executor.deposited("minecraft:oak_log") >= 4);
    CHECK(executor.countItems("minecraft:oak_log") == 0);
    CHECK(blockWorld.findBlocks("minecraft:oak_log", {0, 0, 0}, 12).size() <= 1);
}

void testChunkCache() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    world.set({1, 0, 1}, "minecraft:oak_log");

    struct CountingSource : BlockSource {
        FakeWorld& inner;
        mutable int queries = 0;
        explicit CountingSource(FakeWorld& world_) : inner(world_) {}
        std::string blockAt(const BlockPos& pos) const override {
            ++queries;
            return inner.blockAt(pos);
        }
    };

    CountingSource counting(world);
    CachingBlockSource cache(counting, 4);

    CHECK(cache.blockAt({1, 0, 1}) == "minecraft:oak_log");
    CHECK(cache.blockAt({1, 0, 1}) == "minecraft:oak_log");
    CHECK(counting.queries == 1);
    CHECK(cache.hits() == 1);
    CHECK(cache.misses() == 1);

    world.set({1, 0, 1}, "minecraft:air");
    CHECK(cache.blockAt({1, 0, 1}) == "minecraft:oak_log");  // stale until invalidated
    cache.invalidate({1, 0, 1});
    CHECK(cache.blockAt({1, 0, 1}) == "minecraft:air");
    CHECK(counting.queries == 2);

    cache.invalidateChunk({1, 0, 1});
    CHECK(cache.blockAt({1, 0, 1}) == "minecraft:air");
    CHECK(counting.queries == 3);
}

void testTaskQueue() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    world.set({3, 0, 0}, "minecraft:oak_log");
    world.set({5, 0, 0}, "minecraft:oak_log");

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:wooden_axe");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);

    TaskQueue queue;
    queue.push(std::make_unique<MineBlockTask>(BlockPos(3, 0, 0)));
    queue.push(std::make_unique<MineBlockTask>(BlockPos(5, 0, 0)));

    TaskState state = TaskState::Running;
    for (int i = 0; i < 20000 && state == TaskState::Running; ++i) {
        state = queue.tick(ctx);
        executor.tick();
    }
    CHECK(state == TaskState::Success);
    CHECK(world.blockAt({3, 0, 0}) == "minecraft:air");
    CHECK(world.blockAt({5, 0, 0}) == "minecraft:air");
}


void testLineOfSight() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    world.set({1, 1, 0}, "minecraft:stone");
    BlockWorld blockWorld(world, registry);

    CHECK(hasLineOfSight(blockWorld, {0, 1, 0}, {2, 1, 0}) == false);
    CHECK(hasLineOfSight(blockWorld, {0, 1, 0}, {0, 1, 2}) == true);
    CHECK(hasLineOfSight(blockWorld, {0, 1, 0}, {0, 1, 0}) == true);

    world.set({1, 1, 0}, "minecraft:air");
    CHECK(hasLineOfSight(blockWorld, {0, 1, 0}, {2, 1, 0}) == true);
}

void testBridgePlanning() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    for (int x = 2; x <= 3; ++x) {
        for (int z = -10; z <= 10; ++z) world.set({x, -1, z}, "minecraft:air");
    }
    BlockWorld blockWorld(world, registry);

    PathFinder finder(blockWorld);
    const PathResult result = finder.compute({0, 0, 0}, GoalBlock({5, 0, 0}));
    CHECK(result.found);
    CHECK(result.placeAt.size() == result.path.size());
    int placements = 0;
    for (const auto& entry : result.placeAt) {
        if (entry) ++placements;
    }
    CHECK(placements >= 2);

    PathSettings noBridge;
    noBridge.allowBridging = false;
    PathFinder conservative(blockWorld, noBridge);
    CHECK(!conservative.compute({0, 0, 0}, GoalBlock({5, 0, 0})).found);

    // One block is not enough to cross a two-wide chasm.
    PathSettings oneBlock;
    oneBlock.maxPlacements = 1;
    PathFinder limited(blockWorld, oneBlock);
    CHECK(!limited.compute({0, 0, 0}, GoalBlock({5, 0, 0})).found);

    PathSettings twoBlocks;
    twoBlocks.maxPlacements = 2;
    PathFinder enough(blockWorld, twoBlocks);
    CHECK(enough.compute({0, 0, 0}, GoalBlock({5, 0, 0})).found);
}

void testBridgeNeedsBlocksInInventory() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    for (int x = 2; x <= 3; ++x) {
        for (int z = -10; z <= 10; ++z) world.set({x, -1, z}, "minecraft:air");
    }

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:cobblestone");  // only one

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);

    GetToBlockTask task({5, 0, 0}, 0.5);
    CHECK(run(task, ctx) == TaskState::Failed);
    CHECK(executor.position() == BlockPos(0, 0, 0));
}

void testBridgeExecution() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    for (int x = 2; x <= 3; ++x) {
        for (int z = -10; z <= 10; ++z) world.set({x, -1, z}, "minecraft:air");
    }

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:cobblestone");
    executor.give("minecraft:cobblestone");
    executor.give("minecraft:cobblestone");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);

    GetToBlockTask task({5, 0, 0}, 0.5);
    CHECK(run(task, ctx) == TaskState::Success);
    CHECK(executor.position() == BlockPos(5, 0, 0));
    CHECK(executor.placements().size() >= 2);
    CHECK(blockWorld.isSolid({2, -1, 0}));
    CHECK(blockWorld.isSolid({3, -1, 0}));
}

void testMineAroundWall() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    world.set({3, 0, 0}, "minecraft:oak_log");
    for (int z = -1; z <= 1; ++z) {
        for (int y = 0; y <= 2; ++y) world.set({2, y, z}, "minecraft:stone");
    }

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:iron_axe");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);

    MineBlockTask task({3, 0, 0});
    CHECK(run(task, ctx) == TaskState::Success);
    CHECK(world.blockAt({3, 0, 0}) == "minecraft:air");
    CHECK(executor.position() != BlockPos(0, 0, 0));
}


void testBlockValue() {
    BlockRegistry registry;
    CHECK(blockValue(registry.traits("minecraft:diamond_ore")) >
          blockValue(registry.traits("minecraft:iron_ore")));
    CHECK(blockValue(registry.traits("minecraft:iron_ore")) >
          blockValue(registry.traits("minecraft:coal_ore")));
    CHECK(blockValue(registry.traits("minecraft:coal_ore")) >
          blockValue(registry.traits("minecraft:oak_log")));
    CHECK(blockValue(registry.traits("minecraft:oak_log")) >
          blockValue(registry.traits("minecraft:stone")));
    CHECK(blockValue(registry.traits("minecraft:torch")) == 0.0);

    CHECK(cheapestBuildingBlock(registry, {"minecraft:diamond_block", "minecraft:dirt"}) ==
          "minecraft:dirt");
    CHECK(cheapestBuildingBlock(registry, {"minecraft:diamond_pickaxe"}) == "");
    CHECK(cheapestBuildingBlock(registry, {}) == "");
}

void testBridgeUsesCheapestBlock() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    for (int x = 2; x <= 3; ++x) {
        for (int z = -10; z <= 10; ++z) world.set({x, -1, z}, "minecraft:air");
    }

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:diamond_block");
    executor.give("minecraft:dirt");
    executor.give("minecraft:dirt");
    executor.give("minecraft:dirt");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);

    GetToBlockTask task({5, 0, 0}, 0.5);
    CHECK(run(task, ctx) == TaskState::Success);
    CHECK(executor.countItems("minecraft:diamond_block") == 1);
    CHECK(executor.countItems("minecraft:dirt") == 1);
    for (const std::string& material : executor.usedMaterials()) {
        CHECK(material == "minecraft:dirt");
    }
}

void testMineValuables() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    world.set({3, 0, 0}, "minecraft:diamond_ore");
    world.set({-3, 0, 0}, "minecraft:iron_ore");
    world.set({2, 0, 0}, "minecraft:coal_ore");

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:iron_pickaxe");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);

    MineValuablesTask task(20.0, 2, 16);
    CHECK(run(task, ctx) == TaskState::Success);
    CHECK(task.mined() == 2);
    CHECK(world.blockAt({3, 0, 0}) == "minecraft:air");
    CHECK(world.blockAt({-3, 0, 0}) == "minecraft:air");
    CHECK(world.blockAt({2, 0, 0}) == "minecraft:coal_ore");
}

void testSegmentedRepathing() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(80, "minecraft:stone");

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);
    ctx.pathSettings.segmentLength = 16;

    GetToBlockTask task({60, 0, 0}, 0.5);
    CHECK(run(task, ctx) == TaskState::Success);
    CHECK(executor.position() == BlockPos(60, 0, 0));
    CHECK(task.plans() >= 3);
}

void testStuckExecutorFails() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");

    struct StuckExecutor : FakeExecutor {
        using FakeExecutor::FakeExecutor;
        bool moveTo(const BlockPos&) override { return false; }
    };

    StuckExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);

    GetToBlockTask task({5, 0, 0}, 0.5);
    CHECK(run(task, ctx) == TaskState::Failed);
}


void testCommandParsing() {
    Command command = parseCommand("#mine oak_log");
    CHECK(command.kind == Command::Kind::Mine);
    CHECK(command.blockId == "minecraft:oak_log");
    CHECK(command.count == 1);

    command = parseCommand("#mine diamond_ore 5");
    CHECK(command.kind == Command::Kind::Mine);
    CHECK(command.count == 5);

    command = parseCommand("mine stone");  // '#' optional
    CHECK(command.kind == Command::Kind::Mine);
    CHECK(command.blockId == "minecraft:stone");

    command = parseCommand("  #goto 10 64 -20  ");
    CHECK(command.kind == Command::Kind::Goto);
    CHECK(command.target == BlockPos(10, 64, -20));

    command = parseCommand("#chop oak_log 4");
    CHECK(command.kind == Command::Kind::Chop);
    CHECK(command.blockId == "minecraft:oak_log");
    CHECK(command.count == 4);

    command = parseCommand("#valuable 20 3");
    CHECK(command.kind == Command::Kind::Valuable);
    CHECK(command.value == 20.0);
    CHECK(command.count == 3);

    CHECK(parseCommand("#status").kind == Command::Kind::Status);
    CHECK(parseCommand("#stop").kind == Command::Kind::Stop);
    CHECK(parseCommand("#off").kind == Command::Kind::Off);
    CHECK(parseCommand("#on").kind == Command::Kind::On);
    CHECK(parseCommand("#help").kind == Command::Kind::Help);

    CHECK(parseCommand("#fly").kind == Command::Kind::Unknown);
    CHECK(!parseCommand("#fly").error.empty());
    CHECK(parseCommand("#mine").kind == Command::Kind::Unknown);
    CHECK(parseCommand("#mine oak_log zero").kind == Command::Kind::Unknown);
    CHECK(parseCommand("").kind == Command::Kind::Unknown);
}

void testController() {
    BlockRegistry registry;
    FakeWorld world;
    world.fillGround(10, "minecraft:stone");
    world.set({3, 0, 0}, "minecraft:oak_log");
    world.set({-3, 0, 0}, "minecraft:oak_log");

    FakeExecutor executor(world, registry);
    executor.setPosition({0, 0, 0});
    executor.give("minecraft:wooden_axe");

    BlockWorld blockWorld(world, registry);
    TaskContext ctx(blockWorld, executor);
    BotController bot;

    const std::string reply = bot.handle("#mine oak_log 1", ctx);
    CHECK(reply.rfind("queued", 0) == 0);
    CHECK(!bot.idle());

    for (int i = 0; i < 20000 && !bot.idle(); ++i) {
        bot.tick(ctx);
        executor.tick();
    }
    CHECK(bot.idle());
    CHECK(executor.countItems("minecraft:oak_log") >= 1);

    bot.handle("#mine oak_log 1", ctx);
    bot.handle("#off", ctx);
    CHECK(!bot.enabled());
    for (int i = 0; i < 200; ++i) {
        bot.tick(ctx);
        executor.tick();
    }
    CHECK(executor.countItems("minecraft:oak_log") == 1);
    CHECK(bot.status(ctx).find("(paused)") != std::string::npos);

    bot.handle("#on", ctx);
    CHECK(bot.enabled());
    for (int i = 0; i < 20000 && !bot.idle(); ++i) {
        bot.tick(ctx);
        executor.tick();
    }
    CHECK(executor.countItems("minecraft:oak_log") >= 2);

    bot.handle("#goto 5 0 0", ctx);
    CHECK(!bot.idle());
    CHECK(bot.handle("#stop", ctx) == "stopped");
    CHECK(bot.idle());
    CHECK(bot.status(ctx).find("idle") == 0);
}

}  // namespace

int main() {
    testBreakMath();
    testTraitsAndStepCost();
    testNameInference();
    testToolsAndContainers();
    testWalkAroundLava();
    testMineSingleLog();
    testMineTreeAndCollect();
    testObsidianNeedsDiamond();
    testMissingBlockFails();
    testAutoToolSelection();
    testWoodcutter();
    testChunkCache();
    testTaskQueue();
    testLineOfSight();
    testBridgePlanning();
    testBridgeExecution();
    testBridgeNeedsBlocksInInventory();
    testMineAroundWall();
    testBlockValue();
    testBridgeUsesCheapestBlock();
    testMineValuables();
    testSegmentedRepathing();
    testStuckExecutorFails();
    testCommandParsing();
    testController();

    if (failures == 0) {
        std::cout << "all block and task tests passed\n";
        return 0;
    }
    std::cerr << failures << " check(s) failed\n";
    return 1;
}
