# Melody special edition (PC-client port experiment)

This directory is the **special edition**: an experimental port of PC client
modules onto this tree's mobile client. It exists so the experiment stays
separate from the main client — the standard build
(`tools/build-apollon-apk.sh`) never reads these files and is unaffected.

## What is ported

Test subjects, per the experiment scope:

- **Melody KillAura** (`melody_killaura.h`) — ported from the Melody 1.20.51
  Windows client's `Killaura.cpp/.h`: the scan → filter → sort → attack
  pipeline, Single/Multi target modes, hurt-time check, attack-delay counter,
  the `GetRotations` math and the silent-rotation mode, plus Melody's setting
  layout (sliders/enums/bools via the ported framework in `melody_module.h`).
- **Melody Fly** (`melody_fly.h`) — ported from Melody's `Fly.cpp`: the
  StateVector velocity write each tick with Melody's `Speed` ("X-Axis") and
  `Speedy` ("Y-Axis") magnitudes.
- **Module framework** (`melody_module.h`) — Melody's `Module`/`Setting`
  classes with `addSlider`/`addBoolCheck`/`addEnumSetting`/`addColorPicker`,
  minus the ClickGUI, config-JSON, keybind and PC render-utility dependencies.
  Host-tested by `tests/melody_module_test.cpp`.

## What is adapted, and why

The rule of the experiment: **take Melody's C++ logic, use Gatyo's hooks.**

- Melody resolved the game through libhat signature scans against the Windows
  binary. Those signatures are meaningless on the Android ARM64 build, so
  `melody_sdk.h` re-implements the small access surface the modules use with
  this tree's proven facilities (`hook_classes.h` accessors, the shared
  joystick/auth-input readers from `gatyo_bypass_fly.h`, and `FlyVelocity` for
  the StateVector write).
- WASD/space/shift become the touch joystick and fly up/down intents — the
  same resolution the tree's own fly modules use.
- The Killaura attack uses `player->swing()` + `game->attack(target, true)`,
  the tree's proven combat idiom, and targets come from
  `GameplayUserManager::forEachActivePlayer` (players) plus the shared verified
  actor list (mobs), mirroring `eclient_gatyo_aura`.
- Silent rotations are published per tick and written into the
  `PlayerAuthInputPacket` at `0x2c/0x30/0x40` by `eclient_melody::authPacket` —
  the same packet offsets the tree's aura uses.

## Not ported (no verified mobile facility yet)

- Best-weapon-slot switching — the mobile tree has no established inventory
  field offsets. Attacks use the currently held item.
- Wall/visibility range (`BlockSource::getSeenPercent` is not available);
  `wallRange` is kept on the module for parity but unused.
- Melody's `InteractPacket` LEFT_CLICK pre-send (no packet-construction
  facility in this tree).
- The 2D range-circle and target visuals (PC `worldToScreen` camera plumbing).
- Config persistence for Melody settings (session-only for now).

## Corroborated offsets wired in

- **Player → PlayerInventory\*: +0x570** and **PlayerInventory → selectedSlot: +0x10**
  (user device/source analysis, rated strongly supported; +0x10 matches
  Melody's PC SDK verbatim). Wired through `melody::getPlayerInventory` /
  `MelodyPlayerInventory` and used by the Killaura's Switch=Full mode.
- Automatic best-weapon selection still waits for the PlayerInventory →
  Inventory\* offset; the Silent switch mode still waits for the
  ClientInstance → loopbackPacketSender offset.
- `BlockSource::getSeenPercent` was not found as a standalone function;
  `wallRange` remains parity-only.

## Where to find it in-game

The ported modules appear in the standard module lists — **Combat →
"Melody KillAura"** and **Movement → "Melody Fly"** — each opening its own
settings panel (enable checkbox + Melody's settings), plus a combined
**"Melody" page** behind the sidebar button at the bottom of the menu.

## Fallback behavior

- **Gatyo Fly is the fallback flight.** Melody Fly stands down whenever Gatyo
  Fly (`gatoFly`/`bypassFly`) or Fly2 is enabled. The Melody menu page carries
  a "Gatyo Fly (fallback)" checkbox so the fallback is one click away.
- **Gatyo KillAura keeps combat priority.** Melody KillAura stands down while
  `eclient_gatyo_aura` is enabled, and (combat-lab builds) while Auto Use is
  busy or a CPvP session is active — the ported aura can never double-attack
  alongside the tree's own combat stack.

## Build

CI: the **Build Melody special edition APK** workflow
(`.github/workflows/melody-special-edition.yml`) runs the host tests, applies
`tools/prepare-special-edition.py` after the standard prepare, builds and
uploads the `eclient-melody-special-arm64` artifact.

Locally, with the same prerequisites as the standard build:

```bash
tools/build-special-edition-apk.sh /path/to/Minecraft-1.21.111-arm64-v8a.apk
# -> out/eclient-melody-special-arm64.apk
```

The overlay is anchor-checked and aborts rather than guess when the prepared
source does not look as expected; `tests/melody_overlay_test.py` exercises both
combat-lab variants against the pinned archive.

## Status

Experimental. Nothing here is verified on a device: Melody's logic is from the
1.20.51 Windows client and this tree targets the 1.21.111 Android ARM64 build,
so every module needs a cautious in-world test. Velocity writes (Melody Fly)
can trigger server corrections. The install caveats of the standard build
(ephemeral debug signing, world backups) apply to the special edition too.
