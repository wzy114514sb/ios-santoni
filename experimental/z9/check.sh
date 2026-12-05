#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p out
clang -std=c11 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer loader_plan.c bootargs.c test_loader_plan.c -o out/test_loader_plan
./out/test_loader_plan
clang -std=c11 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer adt_cpu.c test_adt_cpu.c -o out/test_adt_cpu
./out/test_adt_cpu
python3 ../../tools/mkadt.py out/santoni-test.adt --native
clang -std=c11 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer adt_cpu.c test_real_adt.c -o out/test_real_adt
./out/test_real_adt out/santoni-test.adt
clang --target=aarch64-none-elf -std=c11 -ffreestanding -fno-builtin -fno-stack-protector -mgeneral-regs-only -mstrict-align -O2 -Wall -Wextra -Werror -c loader_plan.c -o out/loader_plan.o
if [ -n "$(llvm-nm -u out/loader_plan.o)" ]; then llvm-nm -u out/loader_plan.o; exit 1; fi
clang --target=aarch64-none-elf -std=c11 -ffreestanding -fno-builtin -fno-stack-protector -mgeneral-regs-only -mstrict-align -O2 -Wall -Wextra -Werror -c bootargs.c -o out/bootargs.o
if [ -n "$(llvm-nm -u out/bootargs.o)" ]; then llvm-nm -u out/bootargs.o; exit 1; fi
clang --target=aarch64-none-elf -std=c11 -ffreestanding -fno-builtin -fno-stack-protector -mgeneral-regs-only -mstrict-align -O2 -Wall -Wextra -Werror -c adt_cpu.c -o out/adt_cpu.o
if [ -n "$(llvm-nm -u out/adt_cpu.o)" ]; then llvm-nm -u out/adt_cpu.o; exit 1; fi
echo 'PASS: AArch64 freestanding compile has no undefined symbols'
