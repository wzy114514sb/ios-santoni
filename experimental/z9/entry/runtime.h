#ifndef Z9_RUNTIME_H
#define Z9_RUNTIME_H
#include "fdt_diag.h"
struct runtime_record {
    uint64_t stage;
    int32_t result;
    uint32_t fb_issues;
    struct z9_fdt_info info;
};
extern volatile struct runtime_record runtime_record;
extern volatile uint64_t entry_record[];
#endif
