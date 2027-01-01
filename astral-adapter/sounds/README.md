# Astral custom sounds

This folder ships the sounds for the client. Two independent things happen here:

## Pop Sound module

All four files here ship inside the APK assets at patch time (copied to
`assets/astral_sounds/` by `tools/inject-astral-sounds.py`, required — the
build fails if any is missing) and are played locally with
`android.media.SoundPool` whenever the server broadcasts a totem activation
or an attacked target is reported hurt. The **Pop Sound** module lives in
Other: while the toggle is on, the vanilla totem pop is *suppressed at the
level-event hook* and the selected custom clip plays instead. While the
toggle is off, the vanilla sound plays as usual.

Settings:

- **Totem pop sound** — `None`, **poof**, **lolz**, **totem_pop** or
  **use_totem**. Plays when a totem pops (the `SoundTotemUsed` 1052 level
  event / ActorEvent 65, deduped by the same path as Pop Counter).
- **Hit sound** — same list. Plays when the target you attacked is reported
  hurt (the ActorEvent "hurt" signal, 2). Attack → runtime-ID correlation is
  tracked for 5 seconds after your swing; a per-target 200 ms dedup keeps it
  to one sound per hit.
- Each row has its own **Preview** button; previews always play.

No other vanilla sound is touched, and there is no static rebind of
`random.totem`: suppression is runtime-only and scoped to the
`SoundTotemUsed` (1052) level event.

### Pool contents (`AstralSound.java` order)

- `poof.ogg` — a real OGG; the vanilla totem-pop sample (1st pool entry).
- `lolz.wav` — actually a RIFF/WAV (16-bit PCM, 44.1 kHz stereo) stored with
  the `.wav` extension (2nd pool entry).
- `totem_pop.ogg` — byte-identical to `lolz.wav` (a RIFF/WAV with an `.ogg`
  extension; SoundPool/MediaExtractor sniff content, so it still decodes).
  Kept because it was bundled deliberately.
- `use_totem.ogg` — byte-identical to `poof.ogg`. Kept for the same reason.

The duplicates are intentional: the APK must always carry all four
("just in case"), and the injector hard-fails the build if any is missing.
Both bundle files are the files from `popsounds.zip` (`totem_pop.ogg`,
`use_totem.ogg`).

The vanilla pop sound still plays alongside (the server broadcasts it); the
module layers the picked one on top. Knowing the game path: if we ever want
"custom pop replaces vanilla pop" instead of layering, that is a small change
to the existing Route A rebind in this same script.

## Route A (static rebind, hit sounds)

Drop `hit.ogg` (and/or `pop.ogg`) here as well and the patcher will rebind the
matching entries in the decoded `sound_definitions.json` of the vanilla pack,
so the new sound plays through the game's own mixer. Without those files the
step is a no-op.

| File | Rebinds | Default key |
|---|---|---|
| `hit.ogg` | melee hit | `game.player.attack.strong` (`--hit-target weak/hurt/bow` to change) |
| `pop.ogg` | totem/orb/crystal | `random.totem` (`--pop-target crystal/orb` to change) |

Format guidance for those: OGG Vorbis, mono, short.
