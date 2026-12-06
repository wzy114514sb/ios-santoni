#!/usr/bin/env python3
"""Verify both CI patches against the locally reconstructed control source."""
import pathlib
import shutil
import subprocess
import sys
import tempfile

if len(sys.argv) != 3:
    sys.exit('usage: test_marker_patch_sequence.py GEOMETRY_PATCHED_SOURCE ORIGINAL_GEOMETRY_PATCH')
here = pathlib.Path(__file__).resolve().parent
reconstructed, original = map(lambda p: pathlib.Path(p).resolve(), sys.argv[1:])
with tempfile.TemporaryDirectory() as td:
    root = pathlib.Path(td)
    target = root / 'osfmk/arm64/sweet_early.c'
    target.parent.mkdir(parents=True)
    shutil.copyfile(reconstructed, target)
    # Revert the offline geometry-only variant to reconstruct pre-candidate source.
    subprocess.run(['patch', '--batch', '--reverse', '-p1', '-i', str(original)], cwd=root, check=True)
    for name in ('9999-z9-early-console.patch', '9999-z9-stage-markers.patch'):
        patch = str(here / name)
        subprocess.run(['git', 'apply', '--check', patch], cwd=root, check=True)
        subprocess.run(['git', 'apply', patch], cwd=root, check=True)
    subprocess.run([sys.executable, str(here / 'test_early_markers.py'), str(target)], check=True)
