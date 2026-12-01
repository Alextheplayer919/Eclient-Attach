# Experimental Baritone core integration

The original `baritone-core.zip` is retained in the repository. Its complete
contents (including the data, generator, host tests and separate behavior-pack
example) are also unpacked under `apollon-adapter/baritone/core`. The client
build compiles every upstream C++ source. The prepare step renames the core's
`BlockSource` class **only in the temporary build copy** to avoid colliding with
Apollon's Minecraft class. The standalone upstream copy is unchanged. Run
`make -C apollon-adapter/baritone/core test` for upstream tests; run
`make -C apollon-adapter/baritone/core pack` for the separate `.mcpack` demo.
That pack uses scripting/teleports and is not loaded by the C++ client.

In ClickGUI, open Building → Baritone, enable the experimental automation and
enter a command using the button, or type it in Minecraft chat. Type `#help`
in chat for a local description; `#on` enables automation and `#off` pauses it.
An experimental outgoing packet hook attempts to consume `#` messages before
they reach the server; this is not yet verified on-device, so do not type private
content as a command. The hook and its vtable layout are version-specific and
it may fail to intercept chat on a particular connection. The core accepts `#goto x y z`, `#mine block
[count]`, `#chop log [count]`, `#valuable min [count]`, `#status`, `#stop`,
`#on`, `#off` and `#help`. Results go to the module page and live console.
Stop or disable before using conflicting movement/combat modules. This is an
experimental attempt, not verified gameplay; use a disposable backup world.

The bridge attempts block-name reads from Apollon's existing BlockSource API,
position and experimental MoveInputComponent steering and jump, look rotation, Gatyo's documented
start/continue/stop-destroy calls, hotbar tool selection, inventory counting,
item-entity pickup navigation and buildBlock placement against a support block.
Network slot changes use the existing crystal-placement equipment method. It
clears the block cache each tick; core scans and pathfinding are synchronous and
can cause long stalls, especially `#mine` and `#valuable`. No anti-cheat or
server support is guaranteed. Coordinates, eye height, block and item layouts,
face selection and mining call ABIs are version-specific and need device tests.

Movement no longer writes velocity or position. It converts the path direction
into camera-relative axes and temporarily overrides candidate MoveInputComponent
fields (+0x58/+0x5c and jump +0x98) around the original player tick, then
conditionally restores them. A physical joystick overrides automation. These
field meanings and whether the game samples them at that point are unverified;
if the game rewrites or ignores them, the bot will not walk. The live console
reports unavailable or applied input. This is not packet spoofing or proof that
a server will accept the movement. Fly, combat rotations and other movement
modules can still interfere and should be disabled for the initial test.

Known incomplete parts, not silently removed:

* Container opening/deposit has no mapped bridge and explicitly returns failure;
  upstream woodcutter treats inability to deposit as completion.
* Item actors are discovered by type but their stack IDs are not mapped. The
  collection task may approach unrelated dropped items and only verifies the
  requested inventory count. Item names, block names and counts rely on existing
  experimental client offsets and can be wrong; 1.21.93 trait data may differ
  from 1.21.111.
* Placement reports an attempted buildBlock call, not server confirmation;
  the next tick checks the world. Breaking and walking are experimental and
  may do nothing or crash if assumptions are wrong. Some blocks need continuous
  input behavior or special collision logic not present here.
* The original core itself does not implement parkour, crafting, entity avoidance,
  or general multi-block bridging; bundling its files cannot supply those.
* The mobile behavior pack is shipped as source, not installed into Minecraft;
  its JavaScript runtime is separate from the native client. The code generator,
  JSON data and host tests are development materials, not Android runtime assets.
