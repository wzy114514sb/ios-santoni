# Z9 ARM64 entry diagnostic (experimental)

This is an offline research stage, **not a flashable or usable Z9 boot image**.
It packages no DTB, vendor firmware, boot image, operating system, or XNU
loader. The hardware-mode ELF/raw binary produced by `check.sh` has no visible
output and must not be used as evidence of successful execution on a device.
No deployment or device operation is performed by these scripts.

`runtime.S` provides the Linux arm64 Image header and records x0-x3,
CurrentEL, MPIDR, MIDR and its own load address before setting a private stack.
`runtime.c` bounds-checks and parses a bootloader FDT through `fdt_diag.c` and
records discovered memory and simple-framebuffer metadata. Its records stay in
volatile RAM. There is no UART, framebuffer output, persistence, boot image
packaging, cache setup, exception recovery, XNU entry, or restart logic.

The arm64 Image header includes an experimental Qualcomm identification field
from previous investigation. Although the ELF and raw header are validated,
there is no evidence that the Z9 aboot accepts or starts this image, that the
appended DTB will match the device, that its specified ranges are usable, or
that any of these registers have the values shown by QEMU. Never use QEMU
addresses, especially framebuffer or memory values, as Z9 hardware parameters.
The entry assumes a suitable exception level, execution state, writable image,
stack, and usable cache/memory mapping. An aligned non-NULL x0 can still point
to unmapped or unreadable memory and cause a data abort. Parser bounds only
apply when the described extent is physically readable.

## Offline checks

Run `bash check.sh` on Linux with clang, lld, llvm tools, Python 3, dtc and
`qemu-system-aarch64`. The script:

1. Links the non-semihosted artifact and validates Image header and symbols.
2. Runs synthetic FDT host tests. Optionally set both `Z9_STOCK_DTB` and
   `Z9_MERGED_DTB` to local private fixtures to run a seventh parser test;
   neither is distributed.
3. Runs the actual entry and runtime in QEMU `virt` with a Cortex-A53 and
   a QEMU-only semihosting hook. It asserts expected EL1, QEMU FDT and memory
   fields, then independently tests null and unaligned input rejection.

Only QEMU builds compile `qemu_test.c` and define `QEMU_TEST`; the semihosting
hook uses `hlt #0xf000` and is **not suitable for hardware**. QEMU verifies
code paths against an emulated platform, not Z9 aboot, ARM32-to-ARM64
transition, device RAM, FDT readability, display, watchdog, cache state, or
actual transport to userspace. The remaining fundamental blocker is a verified
observation path and trustworthy Z9 runtime data, not another silent image.

`freestanding.c` provides the bytewise `memcpy` emitted by clang for the FDT
struct assignment; the link checks ensure no unresolved runtime symbol remains.
Generated files are under `out/` and must not be committed.
