// Demo controller for the Baritone core, running inside the world via the
// Bedrock Script API. Movement here is a teleport next to the target block and
// breaking is instant: this exercises the command/job loop on a phone, it is
// not the walking bot. Real movement needs SimulatedPlayer (@minecraft/server-gametest).
import { world, system } from "@minecraft/server";

const jobs = new Map();  // player name -> { typeId, count, done, label }
const RADIUS = 24;

function normalise(name) {
    return name.includes(":") ? name : `minecraft:${name}`;
}

function isAir(dimension, pos) {
    const block = dimension.getBlock(pos);
    return block === undefined || block.isAir;
}

function findNearest(dimension, origin, typeId, radius) {
    let best;
    let bestDistance = Infinity;
    for (let dx = -radius; dx <= radius; dx++) {
        for (let dy = -8; dy <= 8; dy++) {
            for (let dz = -radius; dz <= radius; dz++) {
                const pos = { x: Math.floor(origin.x) + dx, y: Math.floor(origin.y) + dy, z: Math.floor(origin.z) + dz };
                const block = dimension.getBlock(pos);
                if (block === undefined || block.typeId !== typeId) continue;
                const distance = dx * dx + dy * dy + dz * dz;
                if (distance < bestDistance) {
                    bestDistance = distance;
                    best = pos;
                }
            }
        }
    }
    return best;
}

function stepJob(player, job) {
    const dimension = player.dimension;
    const target = findNearest(dimension, player.location, job.typeId, RADIUS);
    if (target === undefined) {
        player.sendMessage(`§cno ${job.typeId} within ${RADIUS} blocks`);
        jobs.delete(player.name);
        return;
    }

    const stand = { x: target.x, y: target.y, z: target.z + 1 };
    if (isAir(dimension, stand) && isAir(dimension, { x: stand.x, y: stand.y + 1, z: stand.z })) {
        player.teleport(stand, { dimension });
    }

    dimension.getBlock(target).setType("minecraft:air");
    job.done++;
    if (job.done >= job.count) {
        player.sendMessage(`§a${job.label} done`);
        jobs.delete(player.name);
    }
}

system.runInterval(() => {
    for (const player of world.getPlayers()) {
        const job = jobs.get(player.name);
        if (job !== undefined) stepJob(player, job);
    }
}, 10);

world.beforeEvents.chatSend.subscribe((event) => {
    const message = event.message.trim();
    if (!message.startsWith("#")) return;

    event.cancel = true;
    const player = event.sender;
    const parts = message.slice(1).trim().split(/\s+/);
    const verb = parts[0];

    system.run(() => {
        if (verb === "help") {
            player.sendMessage("§e#mine <block> [count] | #goto <x> <y> <z> | #status | #stop");
        } else if (verb === "status") {
            const job = jobs.get(player.name);
            const pos = player.location;
            player.sendMessage(
                `§e${job ? job.label : "idle"} at ${Math.floor(pos.x)},${Math.floor(pos.y)},${Math.floor(pos.z)}`
            );
        } else if (verb === "stop") {
            jobs.delete(player.name);
            player.sendMessage("§estopped");
        } else if (verb === "mine") {
            if (parts.length < 2) {
                player.sendMessage("§cusage: #mine <block> [count]");
                return;
            }
            const typeId = normalise(parts[1]);
            const count = parts.length > 2 ? parseInt(parts[2], 10) : 1;
            if (!Number.isFinite(count) || count <= 0) {
                player.sendMessage("§ccount must be a positive integer");
                return;
            }
            jobs.set(player.name, { typeId, count, done: 0, label: `mine ${count}x ${typeId}` });
            player.sendMessage(`§aqueued mine ${count}x ${typeId}`);
        } else if (verb === "goto") {
            const [x, y, z] = parts.slice(1).map(Number);
            if (![x, y, z].every(Number.isFinite)) {
                player.sendMessage("§cusage: #goto <x> <y> <z>");
                return;
            }
            player.teleport({ x, y, z }, { dimension: player.dimension });
            player.sendMessage(`§ateleported to ${x},${y},${z}`);
        } else {
            player.sendMessage(`§cunknown command '${verb}'`);
        }
    });
});

world.afterEvents.worldLoad?.subscribe(() => {
    console.warn("[baritone-demo] script loaded");
});
