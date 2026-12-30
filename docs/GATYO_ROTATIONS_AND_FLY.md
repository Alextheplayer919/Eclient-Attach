# Gatyo rotation and Bypass Fly notes

Source: `gatyo shitsrc.zip`, particularly `crystal_common_gatyo.h`,
`gatoaurax_gatyo.h`, `fly_gatyo.h` and `main.cpp`. These are source-derived
claims for the pinned 1.21.111 arm64 library, not proof of server acceptance.

## Rotations

For crystal actions Gatyo computes pitch and yaw from the player's eye position
to the action point: `pitch = -asin(dy / distance)` and
`yaw = -atan2(dx, dz)`, converted to degrees and wrapped. It publishes an
atomic short-lived aim and writes pitch at PlayerAuthInputPacket +0x2c, yaw at
+0x30, and head yaw at +0x40 in its packet-write hook. The spoof expires after
three shared crystal ticks. It applies the spoof after GatoAuraX's spoof, so
crystal aim wins when both are active. Packet timing relative to the actual
attack/build call matters; writing the next packet does not establish that an
action was accepted. Apollon's existing aura rotates only packet yaw at +0x30
and also has local head/pitch/camera controls. Gatyo tracks the user's pitch
separately when modules override local camera rotation, so flight look controls
are not simply reading an aura-controlled pitch.

We have not enabled a new crystal-rotation spoof in E-Client yet: the confirmed
crystal placement path is left intact, and the user asked to examine rotation
methods before deciding how to use them.

## Bypass Fly adaptation

Gatyo estimates joystick direction from the delta between the velocity it left
and the velocity observed at the gravity hook, falling back to position delta.
It reads jump/sneak flags from PlayerAuthInputPacket +136 and temporarily
filters sneak flags while the fly module is active, restoring the original
packet memory after serialization. On normal tick it writes the state vector's
velocity at position +24. The bypass phase is active while rising and moving,
plus a 0.09-second release window; horizontal/vertical speeds interpolate with
distance from origin. Nearby solid blocks select the source's 2-block/tick
horizontal branch. Source defaults include 2.42 normal horizontal, 1.1585
bypass horizontal, 1.62 normal vertical, 1.086 bypass vertical, and -0.1266
glide in blocks per tick near the origin. These are aggressive, not a guarantee
of bypass; corrections, flags, falls, and desync remain possible.

E-Client's separate Bypass Fly module adapts this source and is inactive while
Fly2 is enabled. This integration and its native packet fields have not been
tested on a device. Look tracking is simplified compared with Gatyo when other
rotation modules are active. Disable other flight modules when testing.

## Gatyo KillAura (GatoAuraX) adaptation

`apollon-adapter/gatyo-aura/gatyo_rotation.h` carries Gatyo's 16 rotation
choices and their source algorithms. `gatyo_aura.h` adapts its nearest/multiple
player selection, attack interval, multiplier, hurt check, optional mobs and
local/packet application to Apollon's game wrappers. A separate module keeps
Apollon's original KillAura intact; do not enable both at once. Friends and
bot-list entries are excluded. Gatyo's weapon switching, auto trident, rain
mode, random hit chance and target visualization are not implemented here.
Eclipse uses Gatyo's fixed 1.0 lead, not the unavailable external ping source.

None is no rotation. Strafe exists in Gatyo's dropdown but its source does not
apply its computed sway to the packet or local actor. Other modes calculate
angles from position, velocity, bounding box and sometimes recent movement;
the local look hook can also move the camera, head and body. The input-packet
hook writes pitch +0x2c, yaw +0x30 and head yaw +0x40 after Apollon's original
yaw logic. Rotation output is published without retaining target pointers,
and expires after 500ms without a fresh attack calculation. Mode behavior and
packet timing are unverified on a device or server and do not guarantee a
bypass; use a disposable offline world first.

In the combat build, the module can target the EClientBot NPC or the virtual
fake player when present. Real players take priority by distance and normal
filters apply. The fake target is simulated; hitting it does not prove a
server accepted an attack.

## Touch shortcuts

Other → Shortcuts adds draggable floating module toggles or hold-to-fly up/down
buttons, inspired by Gatyo's screen buttons. Android uses a separate touch
region per shortcut; the rest of the game screen remains interactive. Buttons
are restricted to the HUD, have scale/opacity/position-lock controls, and are
saved by module name in the app's `xal/shortcuts.json`. This is an adaptation,
not the entire Gatyo ClickGUI: quick-chat command buttons and physical-key
bindings were not ported. Shortcuts and their Android touch routing need device
testing.

### CPVP and Smart Offhand (included in the standard experimental build)

Crystal Aura's CPVP mode coordinates with **Gatyo KillAura** (enable both). Enable **Target mobs in CPVP** for mob testing; it also respects the existing mob filters. End crystals are excluded from KillAura targeting. Players remain eligible. Put obsidian and end crystals in the hotbar. CPVP attempts obsidian placement near the target (or uses a suitable existing base), waits until the base is observed, then waits at least the Crystal Aura delay before a KillAura hit attempt. After another delay it attempts up to three crystal placements and attacks. KillAura pauses during the cycle and resumes after its configured tick interval; target changes or failures reset the cycle. Built-in KillAura and Mob Aura are suppressed during CPVP; disable other combat modules that could interfere. A game attack call is an attempt, not proof of server-accepted damage. Console messages report attempts, observations and failures. This sequence and offsets are experimental and need device/server testing; explosions can hurt the player.

Auto Totem retains its normal behavior with Smart disabled. Smart uses separate low-health totem and high-health shield thresholds, optionally requiring four solid surrounding blocks for the shield. Bypass Fly settings expose Gatyo's speed and glide controls; no anti-cheat bypass is guaranteed.

### Predict / PredictEdge

Two Gatyo KillAura rotation modes aim at where the target **will be** instead of
where it is:

* **Predict** — leads the target by `clamp(dist*leadScale, leadMin, leadMax) *
  (1 + speed*speedScale)` ticks, then aims at the centre of the predicted
  hitbox. `leadScale` is the distance term (blocks of lead per block of range);
  `speedScale` is the target-speed term.
* **PredictEdge** — same lead, but aims at the point of the predicted hitbox
  closest to the eye, which maximises effective reach.

The lead velocity is an EMA of the state-vector velocity, and a target that jumps
more than 2 blocks in one tick (pearl / teleport / respawn) resets the filter
rather than throwing the aim across the map.

Prediction is also a **layer**, not just those two modes. *Predict amount* blends
the predicted aim over whatever rotation the active mode produced (0 = off,
1 = aim purely at the prediction), so it can be combined with Smooth, Nemesis,
Vortex, Ragnarok, Eclipse and the rest. `None` and `Strafe` are left untouched,
matching Gatyo's source (Strafe applies no packet rotation at all).

*Backshot* is the "hit them from the back" idea: while the target is moving
**away** from you, the aim is pushed further along its escape direction, so the
swing lands on the rear face of the hitbox instead of falling short behind a
retreating player. It does nothing while the target is approaching or standing
still, because then there is no back to hit.

Sliders in the Gatyo KillAura panel: *Predict distance*, *Predict speed*,
*Predict smoothing*, *Predict amount*, *Backshot*. As with every mode here, this
is a client-side rotation; it does not prove the server accepted the hit.

### Range, Rot range and Reach

Three separate distances, because they do different jobs:

* **Range** — target acquisition radius (scan). 1–32 blocks.
* **Rot range** — how far away the rotations still lock onto a target. Clamped to
  Range. Past it the aura stops turning the player, so the crosshair does not
  keep chasing something that has already escaped.
* **Reach** — how far a swing is actually thrown. 1–6 blocks, default 3.0.

Bedrock's entity interaction range (the distance at which a hit is accepted) is
about **2.9 blocks in survival and 5.6 in creative**, measured to the target's
hitbox; touch input does not extend the entity range (the 6.2/11.5 figures are
for blocks). So anything past ~3 blocks is a whiff: the swing is thrown, the
server rejects it, and the opponent gets a free punish. Keeping Reach at the
real value is what minimizes the damage you take and maximizes the damage you
deal — you only swing when the hit can land, and Rot range lets you keep
tracking the target from further out without wasting swings.

Server-side tolerance is not the client value: a lagging server may accept a hit
a fraction of a block past the nominal range, but that is not a reason to set
Reach high. As with everything here, a thrown swing is an attempt, not proof of
server-accepted damage.

### Quick Commands

Other → Quick Commands lets you add, edit, remove and send saved slash commands (for example `/home new`). Editing uses an Android text dialog; commands are stored in the client configuration directory. Sending is queued to the game tick and uses Gatyo's pinned `MinecraftScreenModel::executeCommand` adapter. It is experimental: commands are subject to server permissions and the call is not proof that the server accepted one. This first version does not yet add quick commands to the floating shortcut buttons.
