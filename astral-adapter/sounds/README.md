# Astral custom sounds (patched vanilla resource pack)

Drop your own sounds in this folder. The APK patcher copies them into the
vanilla resource pack inside the patched APK and rewrites the matching
entries in `sound_definitions.json`, so they play through the game's normal
audio path (volume, mute, distance) with zero code changes.

## What to provide

| File | Replaces | Vanilla key it rebinds |
|---|---|---|
| `hit.ogg` | Your melee hit sound | `game.player.attack.strong` |
| `pop.ogg` | Totem pop | `random.totem` (use `--pop-target` to change) |

Format: **OGG Vorbis**, mono, short (well under 1 s), small (< 150 KB is
plenty). The engine resolves sound names without extensions, so the pack
ships `sounds/astral/hit.ogg` and the definitions point at `sounds/astral/hit`.

## Choosing what the pop file rebinds

`tools/inject-astral-sounds.py` picks the pop target with `--pop-target`:

- `totem`  -> `random.totem`  (default; enemy/ally popping a totem)
- `crystal`-> `random.explode` (end crystal explosion; **also rebinds creeper/TNT**)
- `orb`    -> `random.pop`    (XP orb pickup pop)

And `--hit-target` for the hit file: `strong` (default, successful strong
attack), `weak` (whiff), `hurt` (you taking damage) or `bow` (bow hit).

## How it is wired

`tools/patch-minecraft-apk.sh` calls `tools/inject-astral-sounds.py` after the
game APK is decoded and before it is rebuilt. If this folder has no `.ogg`
files the step is a no-op and the build is unchanged.

If you do not want the sound files committed to git, just drop them in here
locally before running `tools/build-and-patch.sh` / `tools/build-astral-apk.sh`.
