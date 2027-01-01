#!/usr/bin/env python3
"""Inject custom sounds into the decoded Minecraft resource pack.

Runs between `apktool d` and `apktool b` inside tools/patch-minecraft-apk.sh.
Copies the user-provided .ogg files from astral-adapter/sounds/ into the
vanilla pack's sounds/ directory and rewrites the matching entries in
sound_definitions.json, so the swapped sounds ride the game's normal audio
pipeline (volume slider, mute, distance, subtitles if the pack defines them).

Design rules:
- Runtime pop-sound pool assets (poof.ogg / lolz.wav / totem_pop.ogg /
  use_totem.ogg) are REQUIRED. They are bundled in the repo at
  astral-adapter/sounds/ and copied into assets/astral_sounds/ for every build;
  any of the four missing -> exit 4, so a broken checkout never ships a silent
  Pop Sound module. (Requested explicitly: the APK must always carry them.)
- No optional hit.ogg / pop.ogg present -> locate-and-report only, exit 0
  (no-op for the vanilla-rebind feature).
- .ogg present but no usable sound_definitions.json -> exit 3. Never patch a
  guess: the whole point is that the APK must not half-ship a silent swap.
- The locate step always runs so CI logs show the real in-APK pack layout.
"""
import argparse
import json
import os
import shutil
import sys
from pathlib import Path

HIT_KEYS = {
    'strong': 'game.player.attack.strong',
    'weak': 'game.player.attack.nodamage',
    'hurt': 'random.hurt',
    'bow': 'random.bowhit',
}
POP_KEYS = {
    'totem': 'random.totem',
    'crystal': 'random.explode',
    'orb': 'random.pop',
}
REQUIRED = ('game.player.attack.strong', 'random.totem')


def find_definitions(decoded: Path, keys_needed=()):
    candidates = []
    for root, _dirs, files in os.walk(decoded):
        if 'sound_definitions.json' not in files:
            continue
        path = Path(root) / 'sound_definitions.json'
        try:
            data = json.loads(path.read_text(encoding='utf-8'))
        except Exception:
            continue
        # Vanilla format: top-level object of event -> {category?, sounds}
        keys = data if isinstance(data, dict) and len(data) > 50 else {}
        have = [k for k in keys_needed if k in keys]
        candidates.append((path, len(keys), have, root))
    return candidates


def pick_definitions(decoded: Path, keys_needed):
    cands = find_definitions(decoded, keys_needed)
    usable = [c for c in cands if len(c[2]) == len(keys_needed)]
    if len(usable) == 1:
        return usable[0][0], usable
    if len(usable) > 1:
        vanilla = [c for c in usable if 'vanilla' in str(c[0]).lower()]
        chosen = vanilla[0] if vanilla else sorted(usable, key=lambda c: -c[1])[0]
        print(f'warning: {len(usable)} usable sound_definitions.json files; using {chosen[0]}')
        return chosen[0], usable
    return None, cands


def rebind(defs_path: Path, entries):
    data = json.loads(defs_path.read_text(encoding='utf-8'))
    changed = []
    for key, sound_name in entries:
        if key not in data:
            raise RuntimeError(f'{defs_path}: key {key!r} not found; refusing to invent it')
        old = data[key]
        category = old.get('category') if isinstance(old, dict) else None
        new = {'sounds': [sound_name]}
        if category:
            new = {'category': category, **new}
        data[key] = new
        changed.append((key, sound_name))
    defs_path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    return changed


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument('decoded', type=Path, help='apktool decode directory')
    parser.add_argument('sounds_dir', type=Path, help='astral-adapter/sounds directory')
    parser.add_argument('--hit-target', choices=HIT_KEYS, default='strong')
    parser.add_argument('--pop-target', choices=POP_KEYS, default='totem')
    args = parser.parse_args()

    decoded = args.decoded.resolve()
    sounds_dir = args.sounds_dir.resolve()
    if not decoded.is_dir():
        print(f'error: decoded APK directory not found: {decoded}', file=sys.stderr)
        return 2

    present = sorted(sounds_dir.glob('*.ogg')) if sounds_dir.is_dir() else []
    print(f'custom sounds directory: {sounds_dir}')
    print(f'ogg files found: {[p.name for p in present]}')

    candidates = find_definitions(decoded, REQUIRED)
    if candidates:
        for path, count, have, _root in candidates:
            print(f'sound_definitions.json [{count} keys, matched {len(have)}/{len(REQUIRED)}]: {path}')
    else:
        print('no sound_definitions.json found anywhere under the decoded APK')

    # --- pool assets (kept just in case: mirrors of the embedded clips the
    # --- native AAudio engine plays; requested to always ship in the APK) ---
    # Required, always copied: the Pop Sound module must never ship silent.
    pool_map = ('poof.ogg', 'lolz.wav', 'totem_pop.ogg', 'use_totem.ogg')
    pool_missing = [name for name in pool_map if not (sounds_dir / name).is_file()]
    if pool_missing:
        print(f'error: required pop-sound pool assets missing from {sounds_dir}: {pool_missing}',
              file=sys.stderr)
        print('These are bundled in the repo and must ride every APK build ("just in case").',
              file=sys.stderr)
        return 4
    pool_dir = decoded / 'assets' / 'astral_sounds'
    pool_dir.mkdir(parents=True, exist_ok=True)
    for name in pool_map:
        shutil.copyfile(sounds_dir / name, pool_dir / name)
    print('copied pop-sound pool assets ->', pool_dir, list(pool_map))

    hit = sounds_dir / 'hit.ogg'
    pop = sounds_dir / 'pop.ogg'
    entries = []
    if hit.is_file():
        entries.append((HIT_KEYS[args.hit_target], 'sounds/astral/hit'))
    if pop.is_file():
        entries.append((POP_KEYS[args.pop_target], 'sounds/astral/pop'))

    if not entries:
        print('no hit.ogg / pop.ogg provided; leaving vanilla sound definitions untouched')
        return 0

    defs_path, _ = pick_definitions(decoded, [k for k, _ in entries])
    if defs_path is None:
        print('error: sound_definitions.json with the required vanilla keys was not found.',
              file=sys.stderr)
        print('The pack layout differs from what was expected; refusing to guess.', file=sys.stderr)
        return 3

    dest_dir = defs_path.parent / 'astral'
    dest_dir.mkdir(parents=True, exist_ok=True)
    if hit.is_file():
        shutil.copyfile(hit, dest_dir / 'hit.ogg')
    if pop.is_file():
        shutil.copyfile(pop, dest_dir / 'pop.ogg')

    changed = rebind(defs_path, entries)
    print()
    print('Custom sounds injected into', defs_path.parent)
    for key, sound_name in changed:
        print(f'  {key:30s} -> {sound_name}.ogg')
    return 0


if __name__ == '__main__':
    sys.exit(main())
