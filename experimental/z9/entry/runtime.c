#include "runtime.h"

/* x0 and its claimed FDT extent are NOT proven readable on this device.
 * Parser bounds limit offset arithmetic but cannot prevent a data abort when
 * bootloader passes an invalid pointer or inaccessible range. */
volatile struct runtime_record runtime_record;
extern volatile uint64_t entry_record[];

void runtime_main(const void *dtb)
{
    const unsigned char *b = dtb;
    uint32_t size;
    struct z9_fdt_info info;
    int result;
    runtime_record.stage = 1;
    if (!dtb || ((uintptr_t)dtb & 7)) {
        runtime_record.result = Z9_FDT_HEADER;
        runtime_record.stage = 3;
        return;
    }
    /* Caller contract: at least 8 readable bytes, then size readable bytes. */
    size = (uint32_t)b[4]<<24 | (uint32_t)b[5]<<16 | (uint32_t)b[6]<<8 | b[7];
    if (size < 40 || size > 2u*1024u*1024u || (uintptr_t)dtb > UINTPTR_MAX - size) {
        runtime_record.result = Z9_FDT_BOUNDS;
        runtime_record.stage = 3;
        return;
    }
    runtime_record.stage = 2;
    result = z9_fdt_parse(dtb, size, &info);
    runtime_record.result = result;
    if (!result) {
        volatile unsigned char *d = (volatile unsigned char *)&runtime_record.info;
        const unsigned char *s = (const unsigned char *)&info;
        for (unsigned i=0; i<sizeof(info); ++i) d[i]=s[i];
        runtime_record.fb_issues = info.fb_found ? z9_fb_check(&info.fb) : Z9_FB_MISSING;
    }
    __asm__ volatile("dsb sy" ::: "memory");
    runtime_record.stage = 3;
    entry_record[0] = 2;
    __asm__ volatile("dsb sy" ::: "memory");
}
