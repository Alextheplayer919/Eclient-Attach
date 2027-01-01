#!/usr/bin/env python3
"""Usage: python gen-embedded-sounds.py <output.h> [sound_folder]

Adapted from the gen_sounds.py that ships with the CustomSounds module.
Differences from the original, kept deliberately minimal:
  - the slot count is 4 (poof, lolz, totem_pop, use_totem) instead of the
    22-slot Windows layout, matching the 4 bundled files;
  - the output path is an argument instead of a fixed ./EmbeddedSounds.h;
  - byte arrays are wrapped at 24 bytes per line so a 580 KB file does not
    become one unmanageable line (the generated code is otherwise identical);
  - the sound folder defaults to the repo's astral-adapter/sounds (files are
    copied to numbered names 1..4 before invoking this).
Expects files numbered like soundNames (1 = poof, 4 = use_totem),
as .wav, .ogg (Vorbis) or .mp3. Mix them freely. Writes EmbeddedSounds.h."""
import sys, pathlib

output = pathlib.Path(sys.argv[1])
folder = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else pathlib.Path(__file__).resolve().parent.parent / 'astral-adapter' / 'sounds'
files = {p.name.lower(): p for p in folder.iterdir() if p.is_file()}
out = ["#pragma once", "// Include from one .cpp file only.", "#include <cstddef>"]
names, sizes = ["nullptr"], ["0"]
for i in range(1, 5):
    path = next((files[f"{i}{ext}"] for ext in (".wav", ".ogg", ".mp3") if f"{i}{ext}" in files), None)
    data = path.read_bytes() if path else b""
    if not data:
        print(f"no sound for slot {i}, it will be silent")
        names.append("nullptr")
        sizes.append("0")
        continue
    out.append(f"static const unsigned char kSound{i}[] = {{")
    for off in range(0, len(data), 24):
        out.append("    " + ",".join(map(str, data[off:off + 24])) + ",")
    out.append("};")
    names.append(f"kSound{i}")
    sizes.append(str(len(data)))
out.append("static const unsigned char* const kEmbeddedSounds[] = {" + ", ".join(names) + "};")
out.append("static const size_t kEmbeddedSizes[] = {" + ", ".join(sizes) + "};")
output.write_text("\n".join(out) + "\n")
print(f"EmbeddedSounds.h written -> {output}")
