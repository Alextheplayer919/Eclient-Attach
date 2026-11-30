# baritone-core

Standalone C++17 Minecraft automation logic: an A* pathfinder over a voxel world,
a block-knowledge registry, and a task layer that mines and collects. No game
memory, no hooks, no engine dependency. Two seams connect it to a game:
`BlockSource` (read a block id) and `BotExecutor` (move, look, break, inventory).

```
include/pf/blockpos.hpp     BlockPos + std::hash
include/pf/world.hpp        VoxelWorld: isSolid / isPassable / canStand
include/pf/goal.hpp         Goal, GoalBlock, GoalXZ, GoalNear, GoalAnyOf
include/pf/pathfinder.hpp   PathSettings, PathResult, PathFinder (A* + terrain cost)
include/pf/blockinfo.hpp    BlockTraits, tool tiers, vanilla break-time formula
include/pf/blockregistry.hpp BlockRegistry, BlockSource, BlockWorld
include/pf/executor.hpp     BotExecutor interface
include/pf/task.hpp         Task, TaskContext, GetToBlock, MineBlock, MineBlocks, CollectItems
src/*.cpp                   implementations
tests/                      two suites, 17 checks total
```

## Build

```
make test
```

## Use

```cpp
class MySource : public BlockSource {
    std::string blockAt(const BlockPos& p) const override { return read_block_name(p); }
};

class MyExecutor : public BotExecutor { /* move/look/break against the real entity */ };

BlockRegistry registry;
MySource source;
BlockWorld world(source, registry);
MyExecutor executor;

TaskContext ctx(world, executor);
ctx.tool = ToolType::Axe;
ctx.toolLevel = 1;   // wood axe

MineBlocksTask mine("minecraft:oak_log", 64, 32);
CollectItemsTask collect("minecraft:oak_log", 64);

for (;;) {
    const TaskState state = mine.tick(ctx);
    if (state != TaskState::Running) break;
    executor.tick();
}
```

## Block data

`src/generated_blocks.inc` holds 1261 Bedrock blocks with vanilla hardness, tool
family and minimum harvest tier, generated from minecraft-data's Bedrock 1.21.93
dumps (`data/`, see `data/README.md` for provenance). The registry loads those
numbers over the curated fallbacks, so the curated pass only owns flags
(hazardous, flammable, walk multiplier).

Regenerate:

```
python3 tools/gen_block_table.py data/bedrock_1.21.93_blocks.json \
    data/bedrock_1.21.93_items.json > src/generated_blocks.inc
```

## Block knowledge

`BlockRegistry` maps block id to `BlockTraits`: solid, liquid, replaceable,
hazardous, flammable, log, hardness, harvest level, preferred tool, walk
multiplier. Roughly 90 vanilla blocks are defined; unknown ids default to solid
with hardness 1.0. Break time uses the vanilla formula:

```
damage per tick = toolSpeed / hardness / (canHarvest ? 30 : 100)
```

so stone is 2.25 s by hand and 1.125 s with a wooden pickaxe, obsidian is 9.375 s
with a diamond pickaxe and 125 s with a wooden one, and bedrock is infinite.

## Unknown block ids

Anything not curated goes through `inferBlockTraits` (`include/pf/blockinfer.hpp`),
which classifies by naming family: liquids, plants, logs, leaves, planks/fences/
doors, ores (with deepslate hardness), metal blocks, glass, wool, concrete,
terracotta, sandstone, dirt/sand/gravel, ice, obsidian, deepslate, stone family,
slabs/stairs/walls. Anything unmatched stays solid with hardness 1.0.

Hardness and tool cannot be derived from a name, so inference is a coverage
safety net, not a data source. `make classify` builds a small tool that prints
inferred traits for ids on stdin:

```
printf 'minecraft:deepslate_coal_ore\nminecraft:oak_leaves\n' | ./classify
```

## Movement knowledge

`BlockWorld::stepCost` turns traits into path cost: hazardous cells cost 1000
(so paths route around lava and fire), liquids cost 4, soul sand adds 1.5, ice
subtracts 0.23. The pathfinder adds that on top of the geometric move cost, so
walking prefers fast ground and refuses to wade through lava.

## Commands

`BotController` turns chat lines into queued tasks. The `#` is optional.

| command | effect |
|---|---|
| `#mine <block> [count]` | mine N of that block, then pick the drops up |
| `#chop <log> [count]` | chop, collect, and deposit into the nearest container |
| `#valuable <min> [count]` | mine the highest-value blocks at or above `min` |
| `#goto <x> <y> <z>` | walk to coordinates |
| `#status` | current task and position |
| `#stop` | cancel the queue |
| `#on` / `#off` | resume / pause |

```cpp
BotController bot;
bot.handle("#mine oak_log 4", ctx);   // -> "queued mine 4x minecraft:oak_log"
while (running) {
    bot.tick(ctx);      // runs the queue
    executor.tick();    // your adapter advances the game
}
```

The controller only reads the context (position, inventory counts), so it is
independent of how the executor is implemented.

## Block value

`blockValue()` ranks what a block is worth: 100 diamond/emerald/ancient debris,
40 gold, 30 iron, 25 redstone, 20 lapis, 10 copper, 8 coal, 6 logs, 5 containers,
4 planks, 1 other solid blocks, 0 non-solid. It drives two decisions:

- `MineValuablesTask(minValue, count, radius)` mines the highest-value blocks in
  range first and ignores anything below the threshold.
- `cheapestBuildingBlock()` picks the cheapest carried block for bridging, so a
  chasm gets crossed with dirt before diamond blocks. `GetToBlockTask` passes
  that id to `BotExecutor::placeBlock(at, against, itemId)`.

## Repathing

`GetToBlockTask` plans in segments (`PathSettings::segmentLength`, default 24
blocks): long treks are a sequence of bounded searches toward waypoints instead
of one large search. It replans when the path runs out, when the executor drifts
more than 2 blocks off the planned cell, or when it has been stuck for 40 ticks
without moving. `plans()` reports how many searches ran.

## Tools and containers

`toolInfoFor(itemId)` maps vanilla tool ids to `{type, tier}` — wooden/golden and
copper at tier 1-2, stone 2, iron 3, diamond 4, netherite 5. `bestToolFor(block,
inventory)` returns the fastest inventory tool that can actually harvest the
block, or the bare hand. `isContainerBlock(blockId)` covers chests, barrels,
furnaces, hoppers, shulker boxes, crafter, chiseled bookshelf and the rest of the
block-actor containers.

## Tasks

- `TaskQueue` — run tasks in sequence; a failure stops the queue.
- `WoodcutterTask` — chop N logs, collect the drops, walk to the nearest
  container and deposit; tool chosen automatically from the inventory.
- `GetToBlockTask` — plan with `GoalNear`, follow the path, replan on deviation.
- `MineBlockTask` — approach within `ctx.reach`, aim, hold break, confirm the
  block is gone. Fails when the held tool cannot harvest the block.
- `MineBlocksTask` — scan a radius, sort nearest-first, mine until `count`.
- `CollectItemsTask` — walk to dropped items until the inventory has `count`.

## Caching

`CachingBlockSource` wraps a `BlockSource` and caches block ids per 16³ chunk,
with FIFO eviction and `invalidate` / `invalidateChunk` for when the world
changes. `hits()` / `misses()` expose the counters.

## Deliberate gaps

No incremental repathing, no parkour (jumping gaps by sprinting), no
multi-block bridging, no crafting, no entity awareness. `findBlocks` is a brute-force cube
scan (now cheap behind the cache). Each is a next layer, not an oversight.
