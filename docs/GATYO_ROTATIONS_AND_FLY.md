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
action was accepted. E-Client's existing aura rotates only packet yaw at +0x30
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

`astral-adapter/gatyo-aura/gatyo_rotation.h` carries 34 rotation
choices (the original set, the Predict pair and sixteen modes added in the
port below) and their algorithms. `gatyo_aura.h` adapts its nearest/multiple
player selection, attack interval, multiplier, hurt check, optional mobs and
local/packet application to E-Client's game wrappers. A separate module keeps
E-Client's original KillAura intact; do not enable both at once. Friends and
bot-list entries are excluded. Eclipse uses Gatyo's fixed 1.0 lead, not the
unavailable external ping source. The module now includes weapon switching,
Rain Mode and Auto Trident, random hit chance, a global rotation-speed
multiplier and sixteen additional rotation engines; see the port section
below. Target visualization and non-sword/axe/mace weapon classes remain
unimplemented.

## WIHK KillAura (NIBIRU port)

`astral-adapter/wihk-aura/wihk_aura.h` is a standalone port of the NIBIRU
client's KillauraWIHK module ("Hexagonal matrix synchronization protocol").
It ships as a separate COMBAT module ("WIHK KillAura") alongside the Gatyo
KillAura; both never run together — while Gatyo KillAura is enabled, WIHK
stays inert. Friends and bot-list entries are excluded; Anti Bot filtering
applies when enabled. Ported: Range and WallRange (a coarse line check, since
this base has no getSeenPercent offset), APS, the eight rotation modes
(Normal/Strafe/Edge/Smooth/Snap/pitch/Bryanpitch plus the source's None),
MetaRots, Y Offset, Body/Eyes aim, body yaw, randomized hit offsets,
Spawn Delay, Single/Multi target mode, packets per attack, hit chance and
attempts, weapon Switch/Spoof (reuses the Gatyo switch machinery), Mobs
(Extended type filter), RotationRange (orbit aim), the WIHK evasive rotation
engines (Anti Counter / Smart / Hybrid) backed by a short position history,
smoothing curves (Linear/Bezier/Exponential/Sine) and the ring renderer
(ported onto the astral world-mark path). EatStop is wired to the Combat
Lab's eating window (`AcEatingActive`, golden/enchanted golden apples within
~1.5 s of use), which is armed from the useItemOn FastBridge hook; the
upstream `getItemUseDuration` path has no verified offset here. The window is
only present in builds with the Combat Lab enabled. The dead "Prediction"
setting from the source was not ported. Settings are in-memory only, like the
Gatyo aura. Compile-checked and CI-built; never tested on a device.
None is no rotation. Strafe exists in Gatyo's dropdown but its source does not
apply its computed sway to the packet or local actor. Other modes calculate
angles from position, velocity, bounding box and sometimes recent movement;
the local look hook can also move the camera, head and body. The input-packet
hook writes pitch +0x2c, yaw +0x30 and head yaw +0x40 after E-Client's original
yaw logic. Rotation output is published without retaining target pointers,
and expires after 500ms without a fresh attack calculation. Mode behavior and
packet timing are unverified on a device or server and do not guarantee a
bypass; use a disposable offline world first.

In the combat build, the module can target the Steve NPC or the virtual
fake player when present. Real players take priority by distance and normal
filters apply. The fake target is simulated; hitting it does not prove a
server accepted an attack.

## Module keybinds (Other → Keybinds)

Other → Keybinds merges Gatyo's quick commands and on-screen buttons into one
section. The **Quick commands** half lets you add, edit, remove and send saved
slash commands (for example `/home new`). Editing uses an Android text dialog;
commands are stored in the client configuration directory. Sending is queued
to the game tick and uses Gatyo's pinned `MinecraftScreenModel::executeCommand`
adapter. It is experimental: commands are subject to server permissions and the
call is not proof that the server accepted one.

The **On-screen buttons** half adds draggable floating HUD buttons, inspired by
Gatyo's screen buttons. Buttons can toggle modules, send any saved quick command
on tap, or hold-to-fly up/down. Android uses a separate touch region per button;
the rest of the game screen remains interactive. Buttons are restricted to the
HUD, have scale/opacity/position-lock controls, and are saved in the app's
`xal/shortcuts.json` (quick-command buttons are stored by command text, like
Gatyo stores its `!cmd ...` keys). Physical-key bindings stay under Other →
Hotkeys. The whole section needs device testing.

### CPVP and Smart Offhand (included in the standard experimental build)

The Crystal Aura module now hosts the ported Nibiru AutoCrystal/AutoCrystalX suite. Its **Gatyo CPVP (experimental)** section (enable with **Enable CPVP cycle**) coordinates with **Gatyo KillAura** (enable both). While CPVP is enabled, the Nibiru auto crystal is suspended so only the CPVP orchestration runs. Enable **Target mobs in CPVP** for mob testing; it also respects the existing mob filters. End crystals are excluded from KillAura targeting. Players remain eligible. Put obsidian and end crystals in the hotbar. CPVP attempts obsidian placement near the target (or uses a suitable existing base), waits until the base is observed, then waits at least the Crystal Aura delay before a KillAura hit attempt. After another delay it attempts up to three crystal placements and attacks. KillAura pauses during the cycle and resumes after its configured tick interval; target changes or failures reset the cycle. Built-in KillAura and Mob Aura are suppressed during CPVP; disable other combat modules that could interfere. A game attack call is an attempt, not proof of server-accepted damage. Console messages report attempts, observations and failures. This sequence and offsets are experimental and need device/server testing; explosions can hurt the player.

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

### Orbit size (layer over the existing rotations)

The rotations already sweep around the target: Vortex orbits at
`radiusBase * 1.3`, FrontStrafe at its internal orbit radius, Valhalla inside
`max/min` orbit radii, Berserk at `w * 0.8` / `w * 0.4`, Legion at a fixed
0.15, and Nemesis / Alpha / Valhalla / Score / AirHVH Pro spread small lateral
corner offsets. **Orbit size** (`Orbit size##gax`, 0.25–4.0, default 1.0) is a
single multiplier on all of those offsets. Angular speed is untouched: the
clock/tick multipliers that drive each sweep (Vortex `clock * 16`, FrontStrafe
`clock * 3`, Berserk `tick * 0.35`, Legion `clock * 30`, and so on) are exactly
the same, only the arc radius changes. It is not a separate rotation mode — it
scales whatever mode is already selected, so a 1.0 leaves behaviour unchanged.

Larger values put a visibly wider circle around the target before you close
in, which pairs naturally with a raised Rot range: the aura can keep locking
on and sweeping from further away. Smaller values tighten the sweep to the
hitbox. Combined with prediction (`Predict amount`) the orbit circles the
*predicted* position, so wider sweeps still lead a moving target.

### Aim spot (which body part to hit)

Reach in Minecraft is measured as the distance from the attacker's **eye** to
the nearest point of the target's **hitbox** — not to a fixed point like the
head or the centre. The aim point that maximizes legitimate reach is therefore
the part of the hitbox at or nearest your own eye level, with the horizontal
aim kept on the hitbox; that is the **Reach (eye level)** spot and it is the
default. **Vanilla** keeps each mode's own pitch untouched; **Head** pins the
aim high on the box; **Feet** pins it low.

The aim spot is a layer on top of every rotation (like Predict amount): it
re-pitches the rotation so the ray exits the near face of the hitbox at the
chosen height, keeping the mode's yaw (the horizontal sweep / corner cycle)
untouched. Aiming high when the target is above you, low when it is below you,
is the same rule — the clamp puts the aim on the nearest face of the hitbox.

Note this is still an aim rule, not a guarantee: hit registration happens
server-side, and prediction/aim only make the swing land where the player
wants it to. As with Reach, the client cannot force the server to accept a hit.

### Additional rotation engines (port)

Six fast engines, four head-first engines and the FLORA profile family were
ported into the KillAura and registered as rotation modes, plus an HvH
classifier that can pick the mode for you. All of them are client-side rotations on the same packet/local application
paths as the original modes; nothing here proves the server accepted a hit.

**Fast engines**

* **Snap** — locks on hard within a small angular window and holds it.
* **Closest** — closest-to-look selection among the active box corners.
* **FrontsX** — sweeps the front face of the target with a small arc.
* **Astral** — prediction-aware snap with a weighted blend.
* **Hunter** — pursues with an acceleration model and overshoot correction.
* **Cloud** — leads the target by a fixed horizon with an orbit overlay
  (spiral/circle/zigzag), scaled by Orbit size; the orbit map is cleared past
  64 entries.

**Head-first engines** — aim head-led with a delayed body follow, like a real
player whose torso lags the head while turning. All four take a `Body delay`
(ticks locked before the body starts following) plus smoothing and per-tick
speed caps (sliders *HeadFirst V2/V3/V4 ...*):

* **HeadFirst** — fixed tuning (0.35/0.15 lerp scaled by rotation speed),
  6-degree lock gate, body lerp clamped to ±40 degrees.
* **HeadFirst V2** — adaptive lerp with close/far distance scaling, a
  direction-surge boost when the target changes heading, and a locked-ticks
  delay before the body follows.
* **HeadFirst V3** — teleport detection (a 6-block jump resets the tracker
  but keeps velocity history), velocity/acceleration EMA, strafe-heading
  curvature estimation and a confidence estimate from prediction error that
  scales the prediction horizon.
* **HeadFirst V4** — pattern classification (still / straight / circle /
  alternating / jumpy / erratic) driving a pattern-scaled prediction horizon,
  an invalid-box fallback to the real AABB, highest-reach aim fraction
  (“where on the body to aim”) with hysteresis, oscillation damping, and the
  delayed body follow.

Defaults for the head-first tuning are this module's documented choices (the
port sources do not carry them): V2 smoothing 0.40, speed 22 deg/tick, delay 3
ticks; V3 0.40 / 20 / 2; V4 0.35 / 18 / 2. Rot speed scales every smoothing
step globally (Slider **Rotation speed##gax**), and the per-tick angular step
of every rotation is additionally capped (30 degrees per tick at most), so no
mode can snap the camera without bound.

**FLORA** — five polar profiles (**Flora Sunflower**, **Flora Mimosa**, **Flora
Lotus**, **Flora Orchid**, **Flora Auto**) that reweight the step Smooth
already decided: the look and base rate are unchanged, the profile only scales
the step, so it never overshoots (|w| <= 1). **Flora Auto** picks the profile
from the HvH classifier's current style (Mimosa for jitter/snap, Orchid for
spinner, Lotus for idle/locked, Sunflower otherwise). Weights are deterministic
and deterministic-bounded by construction; sliders expose the ten profile
parameters (petals, folds, waves, sharpness, damping...).

**HvHGod** — a per-enemy style classifier (windowed samples, three sightings
plus an eight-tick hold) that maps the detected style onto an existing mode:
a spinner gets Atomic, a jitterer gets Smooth, a snapper gets Nemesis, an
air-strafer gets AirHVH Pro, a face-strafer gets FrontStrafe, a locked-down
target gets Astral and an idle one gets Smooth; anything unclassified gets
FrontsX. Selecting HvHGod as the rotation mode makes the classifier choose the
mode per target; it is not a separate engine.

**Swing discipline**

* A swing is thrown only when the look is within **35 degrees** of the
  closest face of the target (for the modes that drive rotations); looking
  away mid-swing is how clips leak to the opponent.
* **Randomize hit** + **Hit chance** (1–100%) roll per swing whether to throw
  it at all.
* Target acquisition and the Reach check now measure to the closest face of
  the hitbox instead of the feet position, and single-target mode picks the
  candidate closest to your look rather than to your feet.
* A swingable predicate is shared by the weapon switch and the swing loop, so
  the swap and the hit always agree.

**Weapon switching, Rain Mode, Auto Trident** — one shared helper swaps the
held weapon for the attack and swaps back right after (like the swap in the
reference KA, both for the trident context and for the weapon pick):

* **Weapon switch (best weapon)** swaps to the highest-scoring hotbar weapon
  for the hit (Bedrock base damage by exact item name: netherite > diamond >
  iron > stone > golden swords/axes, mace 6, trident 8; ties go to the weapon
  in hand). Swap and restore happen on the same tick path as Auto Use/Crystal
  Aura's equipment packet, so it shares the tested item path.
* **Rain Mode** throws the trident when it is raining over the target *and*
  the sky above the target is open (double-pass scan, cached 10 ticks like the
  reference). The rain level is read from live game memory
  (BlockSource +56 -> Dimension, Dimension +0x1A0 -> Weather, Weather +0x38 =
  rain level > 0.2) via `/proc/self/mem`; the offsets are documented but
  **unverified**, and any failure leaves the feature inert rather than unsafe.
* **Auto Trident** throws the trident when the target stands in water (feet or
  body), regardless of the weather.

Trident picks win over the plain best weapon. All swaps restore the previous
slot after the hit; the earlier *Full (keep best)* / *Silent* split was an
adapter invention and is dropped in favour of the source behaviour. The damage
values are a documented heuristic, not verified vanilla math — and treat the
weather path (unverified offsets) as experimental until tested on a device.

**Rotation speed and the Smooth change** — **Rotation speed##gax**
(0.25–4.0, default 1.0) multiplies every smoothing step in every rotation.
Note that Smooth itself is now gentler than before: its base step is
`clamp(dPitch, ...)*lerp` with `lerp*0.6*rotationSpeed` and a 30 degrees/tick
cap (previously a fixed lerp with no cap), so at the default setting cameras
turn slower and never snap. Raise Rotation speed to push every mode faster.

Other → Keybinds → Quick commands lets you add, edit, remove and send saved slash commands (for example `/home new`). Editing uses an Android text dialog; commands are stored in the client configuration directory. Sending is queued to the game tick and uses Gatyo's pinned `MinecraftScreenModel::executeCommand` adapter. It is experimental: commands are subject to server permissions and the call is not proof that the server accepted one. The same section's **On-screen buttons** half can bind any saved quick command to a floating HUD button, so a command is one tap away in-game.
