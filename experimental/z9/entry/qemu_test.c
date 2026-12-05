/* Test-only QEMU semihosting hook. Never compile this file into a Z9 image. */
#include "runtime.h"
#include <stdint.h>
static void call(uint64_t op, const void *arg) {
    register uint64_t x0 __asm__("x0") = op;
    register const void *x1 __asm__("x1") = arg;
    __asm__ volatile("hlt #0xf000" : "+r"(x0), "+r"(x1) :: "memory");
}
static void out(const char *s) { call(4, s); }
static void hex(uint64_t v) {
    char b[19]="0x0000000000000000";
    const char *h="0123456789abcdef";
    for (unsigned i=0;i<16;i++) b[17-i]=h[(v>>(4*i))&15];
    out(b);
}
static void field(const char *s, uint64_t v) { out(s); hex(v); out("\n"); }
__attribute__((noreturn)) void qemu_test_finish(void) {
    uint64_t status = 0;
    out("Z9_QEMU_BEGIN\n");
    field("entry_stage=",entry_record[0]);
    field("x0=",entry_record[1]);
    field("el=",entry_record[5]);
    field("head=",entry_record[8]);
    field("stage=",runtime_record.stage);
    field("result=",(uint64_t)(int64_t)runtime_record.result);
    field("memory_found=",runtime_record.info.memory_found);
    field("memory_present=",runtime_record.info.memory.present);
    field("memory_base=",runtime_record.info.memory.base);
    field("memory_size=",runtime_record.info.memory.size);
    field("memory_count=",runtime_record.info.memory.count);
    field("fb_found=",runtime_record.info.fb_found);
    field("fb_issues=",runtime_record.fb_issues);
#if defined(QEMU_TEST_FORCE_NULL) || defined(QEMU_TEST_FORCE_UNALIGNED)
    if (entry_record[0]!=1 || runtime_record.stage!=3 ||
        runtime_record.result!=Z9_FDT_HEADER || !entry_record[1] ||
        entry_record[5]!=4 || runtime_record.info.memory_found || runtime_record.info.fb_found) status=1;
#else
    if (entry_record[0]!=2 || runtime_record.stage!=3 || runtime_record.result ||
        !entry_record[1] || entry_record[5]!=4 || !runtime_record.info.memory_found ||
        !runtime_record.info.memory.present || runtime_record.info.memory.base!=0x40000000 ||
        runtime_record.info.memory.size!=0x10000000 || runtime_record.info.memory.count!=1 ||
        runtime_record.info.fb_found || runtime_record.fb_issues!=Z9_FB_MISSING) status=1;
#endif
    out(status ? "Z9_QEMU_FAIL\n" : "Z9_QEMU_PASS\n");
    uint64_t args[2]={0x20026,status};
    call(0x20,args);
    for (;;) __asm__ volatile("wfe");
}
