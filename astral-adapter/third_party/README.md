# Vendored decoders for the Pop Sound (embedded sounds) module

These are the three single-file decoders the embedded-sound engine requires.
They are vendored verbatim (no modifications).

| File | Project | Version | License | Source (fetched 2027-01-01) |
|---|---|---|---|---|
| `dr_libs/dr_wav.h` | mackron/dr_libs | v0.14.7 | Public domain / MIT-0 | https://github.com/mackron/dr_libs |
| `dr_libs/dr_mp3.h` | mackron/dr_libs | v0.7.5 | Public domain / MIT-0 | https://github.com/mackron/dr_libs |
| `stb/stb_vorbis.c` | nothings/stb | v1.25 | Public domain | https://github.com/nothings/stb |

Notes:

- `stb_vorbis.c` is added to the build as its own source file
  (`astral-adapter/third_party/stb/stb_vorbis.c` in `LOCAL_SRC_FILES`), and is
  included with `STB_VORBIS_HEADER_ONLY` by the engine TU.
- OGG files must be Vorbis; Opus-in-OGG is silently skipped by the decoder.
  All sounds must be mono or stereo. Format is detected from the first bytes
  of the file, not from its extension: `RIFF` → dr_wav, `OggS` → stb_vorbis,
  otherwise dr_mp3.
- `totem_pop.ogg` is a RIFF/WAV with an `.ogg` name; the first-byte sniffing
  is what makes it decode anyway.
