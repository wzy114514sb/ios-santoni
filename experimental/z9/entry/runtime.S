.section .text.head, "ax"
.global _head
_head:
    b entry
    .long 0
    .quad 0
    .quad _end
    .quad 0xa
    .long 0
    .long 0x016f2818
    .long 0
    .long _end
    .quad 0
    .ascii "ARM\x64"
    .long 0
entry:
    msr daifset, #0xf
    adr x9, entry_record
    stp x0, x1, [x9, #8]
    stp x2, x3, [x9, #24]
    mrs x10, CurrentEL
    str x10, [x9, #40]
    mrs x10, MPIDR_EL1
    str x10, [x9, #48]
    mrs x10, MIDR_EL1
    str x10, [x9, #56]
    adr x10, _head
    str x10, [x9, #64]
    mov x19, x0
#if defined(QEMU_TEST_FORCE_NULL)
    mov x19, xzr
#elif defined(QEMU_TEST_FORCE_UNALIGNED)
    add x19, x19, #1
#endif
    mov x10, #1
    str x10, [x9]
    dsb sy
    adr x10, stack_top
    mov sp, x10
    mov x0, x19
    bl runtime_main
#ifdef QEMU_TEST
    bl qemu_test_finish
#endif
1:  wfe
    b 1b
.section .data, "aw"
.balign 16
.global entry_record
entry_record:
    .space 80
.balign 16
stack_bottom:
    .space 16384
stack_top:
