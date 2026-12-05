#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p out
f=(--target=aarch64-none-elf -ffreestanding -fno-stack-protector -fno-builtin -mgeneral-regs-only -mstrict-align -O2 -Wall -Wextra -Werror)
clang "${f[@]}" -c runtime.c -o out/runtime.o
clang "${f[@]}" -c fdt_diag.c -o out/fdt_diag.o
clang "${f[@]}" -c freestanding.c -o out/freestanding.o
# Build a non-semihosted artifact for static checks only. It has no output channel.
clang "${f[@]}" -c runtime.S -o out/hardware-entry.o
ld.lld -T runtime.ld --build-id=none -o out/hardware.elf out/hardware-entry.o out/runtime.o out/fdt_diag.o out/freestanding.o
llvm-objcopy -O binary out/hardware.elf out/hardware.bin
[ -z "$(llvm-nm -u out/hardware.elf)" ]
python3 verify_image.py out/hardware.bin
if [ "${Z9_SKIP_PARSER_TESTS:-0}" != 1 ]; then python3 test_fdt_diag.py; fi
for scenario in normal null unaligned; do
  extra=()
  if [ "$scenario" = null ]; then extra=(-DQEMU_TEST_FORCE_NULL); fi
  if [ "$scenario" = unaligned ]; then extra=(-DQEMU_TEST_FORCE_UNALIGNED); fi
  clang "${f[@]}" -DQEMU_TEST "${extra[@]}" -c runtime.S -o out/qemu-entry.o
  clang "${f[@]}" "${extra[@]}" -c qemu_test.c -o out/qemu-test.o
  ld.lld -T runtime.ld --build-id=none -o out/qemu.elf out/qemu-entry.o out/runtime.o out/fdt_diag.o out/qemu-test.o out/freestanding.o
  llvm-objcopy -O binary out/qemu.elf out/qemu.bin
  [ -z "$(llvm-nm -u out/qemu.elf)" ]
  python3 verify_image.py out/qemu.bin
  log=$(mktemp)
  if ! timeout 20 qemu-system-aarch64 -machine virt,virtualization=off -cpu cortex-a53 -m 256M -smp 1 -nodefaults -display none -serial none -monitor none -semihosting-config enable=on,target=native -kernel out/qemu.bin >"$log" 2>&1; then cat "$log"; rm -f "$log"; exit 1; fi
  echo "scenario=$scenario"
  cat "$log"
  grep -q '^Z9_QEMU_PASS$' "$log" || { rm -f "$log"; exit 1; }
  rm -f "$log"
done
