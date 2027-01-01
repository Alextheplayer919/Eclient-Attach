# Astral custom sounds

This folder ships the clips for the **Pop Sound** module. Two copies are
shipped deliberately ("just in case" — requested):

1. **Embedded in `libastral_host.so`** — `tools/gen-embedded-sounds.py`
   converts these four files into `EmbeddedSounds.h` at build time; the
   native engine (`astral-adapter/audio/custom_sounds.h`) decodes them with
   dr_wav / dr_mp3 / stb_vorbis (vendored in `astral-adapter/third_party/`)
   and plays them straight from memory through **AAudio**. This is the path
   that actually runs in-game.
2. **Copied into the APK** at `assets/astral_sounds/` by
   `tools/inject-astral-sounds.py`, which hard-fails the build if any is
   missing. APK consumers may read them via `AAssetManager`; they are also
   the canonical on-disk copies. CI verifies their presence in the packaged
   APK.

The four files (unchanged, bundle exactly as given):

| Pool slot | Name in the UI | File | Real format | md5 (all bytes) |
|---|---|---|---|---|
| 1 | `poof` | `poof.ogg` | OGG Vorbis | `4dd488b5b12145eedbb14882f6544b8e` |
| 2 | `lolz` | `lolz.wav` | RIFF/WAV (16-bit PCM, 44.1 kHz stereo) | `16ae96fdb2db4884ae7fc045bd99bac9` |
| 3 | `totem_pop` | `totem_pop.ogg` | RIFF/WAV with an `.ogg` name | `16ae96fdb2db4884ae7fc045bd99bac9` |
| 4 | `use_totem` | `use_totem.ogg` | OGG Vorbis, byte-identical to `poof.ogg` | `4dd488b5b12145eedbb14882f6544b8e` |

Duplicates are intentional: the pool is indexed by slot, and the APK must
always carry all four. OGG must be Vorbis (Opus-in-OGG decodes to silence);
slots accept mono or stereo sounds; the decoder sniffs the first bytes
(`RIFF` → dr_wav, `OggS` → stb_vorbis, otherwise dr_mp3) rather than trusting
the extension.

## Module behavior (Other → Pop Sound)

- **Totem pop sound** — played when the server reports a totem activation
  (`ActorEvent 65`, with the `SoundTotemUsed` 1052 level event swallowed
  while enabled so vanilla does not double-play).
- **Crystal sound** — played when a type-71 (ender crystal) actor you
  attacked reports `ActorEvent 3` (death) within 1000 ms.
- **Hit sound** — played when an attacked target reports `ActorEvent 2`
  (hurt); per-target 200 ms dedup, targets tracked for 5 s.
- **Kill sound** — played when an attacked target reports `ActorEvent 3`
  (death); fires once per target.
- `None` mutes that category; the vanilla sounds are only ever replaced for
  the totem pop, and only while the module is on.
- Each row has its own **Preview** button; previews always play.
- **LevelSoundEvent is not used**: we have no verified offset for its
  handler, so crystal/hurt correlation goes through runtime ids instead.

## Route A (static rebind, optional)

Drop `hit.ogg` (and/or `pop.ogg`) here and the patcher will also rebind the
matching entries in the decoded vanilla `sound_definitions.json`, so the new
sound plays through the game's own mixer (volume slider, mute). Without
those files the step is a no-op.

| File | Rebinds | Default key |
|---|---|---|
| `hit.ogg` | melee hit | `game.player.attack.strong` (`--hit-target weak/hurt/bow` to change) |
| `pop.ogg` | totem/orb/crystal | `random.totem` (`--pop-target crystal/orb` to change) |
