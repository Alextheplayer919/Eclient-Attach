# Astral custom sounds

This folder ships the sounds for the client. Two independent things happen here:

## Pop Sound module (Option the user picked in the panel)

`poof.ogg` and `lolz.wav` ship inside the APK assets at patch time (copied to
`assets/astral_sounds/` by `tools/inject-astral-sounds.py`) and are played
locally with `android.media.SoundPool` whenever the server broadcasts a totem
activation. The **Pop Sound** module lives in Other: while the toggle is on,
the vanilla totem pop is *suppressed at the level-event hook* and the selected
custom clip plays instead. While the toggle is off, the vanilla sound plays
as usual. The dropdown switches between **poof** and **lolz** by name.

No other vanilla sound is touched, and there is no static rebind of
`random.totem`: suppression is runtime-only and scoped to the
`SoundTotemUsed` (1052) level event.

- `poof.ogg` — the file you gave us as `use_totem.ogg` (a real OGG; the
  vanilla totem-pop sample).
- `lolz.wav` — the file you gave us as `totem_pop.ogg`, but it is actually a
  RIFF/WAV (16-bit PCM, 44.1 kHz stereo) with an `.ogg` name, so it is stored
  with the `.wav` extension; Java plays it natively and no conversion is
  needed.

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
