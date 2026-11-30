#!/usr/bin/env python3
"""Zip mobile-pack/ into baritone-demo.mcpack."""
import os
import zipfile

ROOT = os.path.join(os.path.dirname(__file__), "..")
SOURCE = os.path.join(ROOT, "mobile-pack")
OUTPUT = os.path.join(ROOT, "baritone-demo.mcpack")

with zipfile.ZipFile(OUTPUT, "w", zipfile.ZIP_DEFLATED) as archive:
    for root, _, files in os.walk(SOURCE):
        for name in files:
            path = os.path.join(root, name)
            archive.write(path, os.path.relpath(path, SOURCE))
print("wrote", OUTPUT)
