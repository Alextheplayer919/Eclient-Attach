# BlockActor render anti-crash (Android arm64)

Port of the user-attached Windows 1.20.51.1 x64 patch
("PARCHE ANTI-CRASH BLOCKACTOR / CARTELES / MARCOS", MelodyV2 / libhat / MinHook)
to the experimental E-Client Android build.

## The Windows bug being fixed

- Exception `0xC0000005` (access violation) reading `[NULL + 0x10]`.
- Faulting RVA `Minecraft.Windows.exe+0x14834D0`, dispatched from
  `BlockActorRenderDispatcher::render` (RVA `0x1489130`, 11-parameter `__fastcall`).
- Trigger: malformed 3D block entities (signs, item frames, banners).
- The patch wraps the dispatcher and `SignRenderer::render` in SEH
  `__try/__except`; the pointer of the offending block actor is stored in a
  circular 32-entry blacklist and is skipped on later frames.

## Why a mechanical port does not exist

- There is no SEH on Android; exception handling for synchronous faults has to
  be built on `sigaction` + `sigsetjmp/siglongjmp`.
- The 1.21.111.1 INTERNALCPP export (AArch64, pinned library
  `libminecraftpe.so` sha256 `65b9a431…`, imageBase `0x233298`, text
  `0x4fd5240..0xfe1227c`) contains **no** `BlockActorRenderDispatcher` class,
  symbol or vtable. `BlockActorRenderer` exists but exposes no vtable slots.
  The Windows signature bytes/RVA cannot be reused.
- The Windows faulting site is a different function than the dispatcher, so
  guarding the block-entity renderer entry points covers the same fault class.

## What this implementation does

`eclient-adapter/blockactor-guard/blockactor_crash_guard.h`, namespace
`eclient_blockactor_guard`, installed from `hack_thread` right after
`eclient_pop::InstallHooks()` (and after `eclientValidateTarget()` passes).

1. Installs `SIGSEGV`/`SIGBUS` handlers (`SA_SIGINFO`, chained to the previous
   handler for any fault outside a guarded call; previous handler that returns,
   or none usable, leads to `signal(SIG_DFL); raise(sig)` so crash reporting
   and core dumps behave as if the guard were absent).
2. Inline-hooks 20 INTERNALCPP-verified block-entity renderer slot-3 functions
   (the large, verified render-like bodies) via the existing `A64HookFunction`.
   Each hook calls the original under `GuardCall` (`sigsetjmp(…, 1)`); a fault
   inside the call is unwound into the hook, the actor is skipped for this
   frame, and `RecoveredCount()` increments.
3. Before trusting a candidate, installation verifies:
   - the candidate lies inside `[textAddress, textEnd)` of the pinned library;
   - `dl_iterate_phdr` reports the resolved address inside an **executable**
     `PT_LOAD` of `libminecraftpe.so`;
   - the first instruction is a plausible prologue (PACI* hint space, 64-bit
     STP/LDP pair class, or `sub sp, sp, #imm` with Rn=Rd=sp).
   Candidates failing any check are skipped and logged; the rest are hooked.
4. Crash reports: every recovered fault (and every *unguarded* fault) writes a
   small txt to `/data/data/<package>/xal/eclient-anticrash/` on-device, named
   `recovered-<epoch>-<n>.txt` or `unguarded-<epoch>-<n>.txt`. Contents: time,
   thread id, signal/si_code, fault address, fault PC, the offset of the PC
   within `libminecraftpe.so` (directly searchable in
   `INTERNALCPP_OFFSETS_1.21.111.1.json`), the renderer name for recovered
   faults, the `this`/render-data pointers, and the running recovery counter.
   The directory is created at install time. Reports are capped at 64 per
   session; if the directory cannot be created, dumping is disabled and the
   guard keeps working (logcat only). Unguarded reports are written *before*
   chaining to the previous handler, so the file survives the crash.

Hooked candidates (INTERNALCPP export; slot 3; status `verified`; frame
prologues ≥ 800 B):

| Offset | Renderer | | Offset | Renderer |
|---|---|---|---|---|
| `0x7c7d624` | SignRenderer | | `0x7cb5d68` | EnchantingTableRenderer |
| `0x7cb79b4` | HangingSignRenderer | | `0x7cb3a78` | DecoratedPotRenderer |
| `0x678c40c` | ItemFrameRenderer | | `0x7cabc60` | CampfireBlockRenderer |
| `0x7ca3db4` | BannerRenderer | | `0x7ca8d44` | BellBlockActorRenderer |
| `0x7c80bf8` | SkullBlockRenderer | | `0x7cba8a4` | PistonBlockActorRenderer |
| `0x7ca6b28` | BeaconRenderer | | `0x7cb94a0` | MovingBlockActorRenderer |
| `0x7ca82d0` | BedRenderer | | `0x7c79100` | CopperGolemStatueRenderer |
| `0x7c7b46c` | ShulkerBoxRenderer | | `0x679ccdc` | ShelfRenderer |
| `0x7cb8234` | LecternRenderer | | `0x7cab5d0` | BrushableBlockRenderer |
| `0x7cacbec` | ChalkboardRenderer | | `0x500194c` | EndGatewayRenderer |

## What was deliberately not ported

- **The 32-entry circular bad-actor blacklist.** The dispatcher hook that
  keyed it does not exist in 1.21.111.1. Keying it on the renderer hook's
  third argument (block-actor render data) risks blacklisting a
  frame-constant/recycled pointer and hiding every block entity on screen.
  The Windows `SignRenderer` half of the original also called the original
  under SEH every frame without blacklisting, and per-frame recovery for a
  bad actor costs microseconds. If the dispatcher is ever identified, adding
  the blacklist is a small change.
- **NoRender integration.** The Windows hook consulted the NoRender module.
  Block entities remain visible; this is an anti-crash, not a render filter.
- **Menu toggle / config key.** The Windows patch had none. A toggle can be
  added to `module_menu.h` if wanted (e.g. to A/B an on-device crash report).

## Limitations and risks (read before enabling on-device)

- The INTERNALCPP export is RTTI/vtable-derived, not ground truth; "render"
  is inferred from size, prologue kind and slot numbering. If the pinned
  library revision changes, the install-time checks reject stale addresses
  rather than hooking the wrong function — the anti-crash silently disables
  itself (fail-open) instead of corrupting the renderer.
- Only ≤8 integer and ≤8 floating-point register arguments can be wrapped
  (AAPCS64), and `x8` (indirect result) is not forwarded; guarded renderers
  are void by convention, as were the Windows originals.
- No alternate signal stack: a stack-overflow fault inside a guarded call is
  not recoverable.
- Skipping a faulting render mid-flight can leave the render context
  part-consumed for that one draw; other rendering is unaffected.
- The exception path skips C++ destructors for frames between `sigsetjmp`
  and the fault. Render entry points in this call graph are plain C-like
  code, same as the SEH original.

## Build and test wiring

- `tools/prepare-eclient-adapter.py` copies the header into the JNI build and
  includes it from `main.cpp`; `eclient_blockactor_guard::InstallHooks()` is
  injected immediately after `eclient_pop::InstallHooks();` inside
  `hack_thread`, behind the same target-validation gate.
- Host test: `tests/blockactor_crash_guard_test.cpp` covers the guard core
  (argument forwarding, fault recovery at `NULL+0x10`, nested guards, depth
  limit, mask restoration, recovery counter). It is not currently wired into
  CI (workflow change pending user approval).
- The arm64 install path was smoke-tested on host with a stand-in
  `libminecraftpe.so` (both the accept and reject branches); the recovery
  logic is host-tested; the actual render hooks have **not** run on-device.

## Crash reports

When a fault is recovered in-game, send the newest
`recovered-*.txt` together with `adb logcat -s EClient`. When the game dies
outright, send the newest `unguarded-*.txt` instead — it carries the fault PC;
subtracting the `libminecraftpe.so` load base and searching the INTERNALCPP
export identifies the crashing function in one step. A stock tombstone (if one
was captured) still helps confirm the path.

## On-device validation checklist

1. Build the experimental APK (CI) and install on the phone.
2. Open a world with signs, hanging signs, item frames and banners; confirm
   normal rendering (logcat should show
   `[AntiCrash] block-actor render guard hooked N renderer(s)` with N>0).
3. Open the previously crashing world; the game should stay up and log
   `[AntiCrash] recovered from render fault in <Name> …` (rate-limited), and a
   `recovered-*.txt` report should appear in `/data/data/com.mojang.minecraftpe/xal/eclient-anticrash/`.
4. If N>0 is never logged or everything is rejected, capture `adb logcat -s EClient`
   — the install-time checks will say which candidate failed and why.
