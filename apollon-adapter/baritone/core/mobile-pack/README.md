# Baritone Core demo pack (Bedrock Script API)

A behavior pack that adds `#` commands to a world you host. It runs JavaScript
inside the game through `@minecraft/server` — no client modification, no memory
patching.

## What it does

- `#mine <block> [count]` — find the nearest matching block, move next to it,
  clear it.
- `#goto <x> <y> <z>` — teleport.
- `#status` — current job and position.
- `#stop`, `#help`.

Movement is a teleport and breaking is instant. This is a demo of the command and
job loop on a real device, not the walking bot: the walking bot needs
`SimulatedPlayer` from `@minecraft/server-gametest`, which is beta-only.

## Install on Android

1. Copy `baritone-demo.mcpack` to the phone (Downloads is fine).
2. Tap the file. Android offers "Open with Minecraft" — accept.
3. In Minecraft, create or edit a world:
   - Resource/Behaviour packs: activate **Baritone Core (demo)** under Behaviour Packs.
   - Game settings: turn **Cheats** on.
   - Experiments: **Beta APIs** only if you later add the gametest module.
4. Enter the world, open chat, type `#mine oak_log 4`.

If the world loads with a script error, the `@minecraft/server` version in
`manifest.json` does not match the build. Try `"1.13.0"`, `"2.0.0"`, or the
version listed under `@minecraft/server` in the creator docs for your game
version, then re-import.

## Rebuild

```
make pack
```
