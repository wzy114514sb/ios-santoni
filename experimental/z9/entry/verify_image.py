#!/usr/bin/env python3
"""Check Image header invariants; does not claim device boot compatibility."""
from pathlib import Path
import struct
import sys
p = Path(sys.argv[1]); image = p.read_bytes()
if len(image) < 64:
    raise SystemExit('short ARM64 Image header')
text_offset, image_size, flags = struct.unpack_from('<QQQ', image, 8)
magic = image[56:60]
if magic != b'ARM\x64' or text_offset != 0 or image_size != len(image):
    raise SystemExit('bad ARM64 Image header or binary extent')
if flags != 0xa or len(image) % 8:
    raise SystemExit('unexpected flags or alignment')
if struct.unpack_from('<I', image, 36)[0] != 0x016f2818:
    raise SystemExit('missing experimental Qualcomm image identifier')
if struct.unpack_from('<I', image, 44)[0] != len(image):
    raise SystemExit('unexpected Qualcomm image size field')
print(f'PASS: {p} Image header, {len(image)} bytes')
