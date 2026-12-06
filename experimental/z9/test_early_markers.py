#!/usr/bin/env python3
"""Host-test the actual patched XNU source; no device or XNU execution."""
import pathlib
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("usage: test_early_markers.py PATH_TO_PATCHED_SWEET_EARLY_C")
source = pathlib.Path(sys.argv[1]).read_text()
address = '(volatile uint8_t *)(uintptr_t)0x90001000'
barrier = '__asm__ volatile("dsb sy" ::: "memory");'
wfe = '__asm__ volatile("wfe");'
for token in (address, barrier, wfe, '#define Z9_EARLY_FB_EXPERIMENTAL 1',
              '#define EARLY_W 320u', '#define EARLY_H 360u',
              '#define EARLY_STRIDE 960u', 'x = stage * 15'):
    if token not in source:
        sys.exit(f'missing expected source fragment: {token}')
if source.count(address) != 1:
    sys.exit('unexpected framebuffer pointer count')
source = source.replace(address, 'host_region+1').replace(
    barrier, '__asm__ volatile("" ::: "memory");').replace(wfe, '__builtin_trap();')
test = pathlib.Path(__file__).with_suffix('.c').resolve()
with tempfile.TemporaryDirectory() as td:
    root = pathlib.Path(td)
    (root / 'arm64').mkdir()
    (root / 'kern').mkdir()
    (root / 'arm64/sweet_early.h').write_text(
        '#include <stdint.h>\n#include <stdarg.h>\nextern uint8_t host_region[];\n')
    (root / 'kern/misc_protos.h').write_text(
        '#include <stdarg.h>\nvoid _doprnt(const char*,va_list*,void (*)(char),int);\n')
    (root / 'sweet_early.c').write_text(source)
    executable = root / 'test'
    subprocess.run(['clang', '-std=c11', '-Wall', '-Wextra', '-Werror',
                    '-fsanitize=address,undefined', '-DSWEET', '-DSANTONI',
                    '-I', str(root), str(test), str(root / 'sweet_early.c'),
                    '-o', str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
