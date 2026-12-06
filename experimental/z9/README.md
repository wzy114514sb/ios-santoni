# Z9 experimental XNU loader components

This directory contains early, standalone components for investigating XNU
bring-up on the XTC Z9. They are **not** connected to the upstream shim or
XNU build and do not constitute a bootable image. The XNU workflow still
builds the Santoni configuration; its artifacts are not Z9 kernels.

`loader_plan` validates a SWEETXNU v1 payload against independently verified
physical memory and exclusion ranges, and can copy its segments into a
caller-supplied RAM mapping. `bootargs` constructs experimental XNU boot
arguments; `adt_cpu` updates CPU state in an Apple device tree. These pieces
have host tests, but no Z9 hardware validation.

The caller must establish all physical addresses and mappings, keep the
validated plan and payload immutable and non-aliased, and implement the
remaining entry path, cache maintenance, exception-level setup, and jump.
The actual Z9 memory layout, framebuffer and other runtime state remain to be
verified. No boot, flash, or hardware test is implied by these tests.

Run `bash experimental/z9/check.sh` from the repository root on Linux with
Clang, LLVM tools and Python 3 installed. It runs ASan/UBSan host tests,
exercises a Santoni-generated ADT as a parser fixture, and checks that the
AArch64 freestanding objects have no undefined symbols. The fixture is not a
Z9 device tree, and passing tests does not establish hardware compatibility.
Generated files go to the ignored `experimental/z9/out/` directory.

The opt-in `z9_early_display` GitHub Actions build applies both
`9999-z9-early-console.patch` and `9999-z9-stage-markers.patch`. The latter
places 21 stage indicators within the experimental 320-pixel display. The
workflow tests the patched console on the host under ASan/UBSan, but this does
not establish the physical framebuffer mapping or that XNU can boot on Z9.
The default workflow does not apply either experimental patch.
