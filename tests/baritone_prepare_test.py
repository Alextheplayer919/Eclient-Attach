#!/usr/bin/env python3
"""Verify the entire core survives generated JNI preparation without name clashes."""
import os
import subprocess
import tempfile
import zipfile
from pathlib import Path
root = Path(__file__).resolve().parents[1]
archive = root / 'Apollon_Client_ImGui_v4.62_1.21.111 (3).zip'
prefix = 'Apollon_Client_ImGui/app/src/main/jni/'
with tempfile.TemporaryDirectory() as tmp:
    with zipfile.ZipFile(archive) as z:
        for info in z.infolist():
            if info.filename.startswith(prefix): z.extract(info, tmp)
    jni = Path(tmp) / prefix
    for enabled in ('1', '0'):
        # Use fresh upstream files for each mode.
        if enabled == '0':
            with zipfile.ZipFile(archive) as z:
                for info in z.infolist():
                    if info.filename.startswith(prefix): z.extract(info, tmp)
        subprocess.run(['python3', str(root/'tools/prepare-apollon-adapter.py'), str(jni)],
                       check=True, env={**os.environ, 'ECLIENT_COMBAT_LAB': enabled})
        mk = (jni/'Android.mk').read_text()
        sources = list((root/'apollon-adapter/baritone/core/src').glob('*.cpp'))
        for src in sources:
            assert 'baritone-core/src/' + src.name in mk
        assert 'class PFBlockSource' in (jni/'baritone-core/include/pf/blockregistry.hpp').read_text()
        assert 'class BlockSource' in (root/'apollon-adapter/baritone/core/include/pf/blockregistry.hpp').read_text()
        assert (jni/'baritone-core/mobile-pack/manifest.json').exists()
        assert (jni/'chat_commands.h').exists()
        if enabled == '1':
            assert '#include "baritone_adapter.h"' in (jni/'main.cpp').read_text()
print('Baritone preparation passed in both build modes')
