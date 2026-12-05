#ifndef Z9_FDT_DIAG_H
#define Z9_FDT_DIAG_H

#include <stdint.h>
#include <stddef.h>

/* No physical-access guarantee is implied by a successful parse. */
enum z9_fdt_result { Z9_FDT_OK = 0, Z9_FDT_HEADER = -1,
    Z9_FDT_BOUNDS = -2, Z9_FDT_STRUCTURE = -3, Z9_FDT_VALUE = -4 };
enum z9_fdt_status { Z9_STATUS_ABSENT = 0, Z9_STATUS_OK = 1,
    Z9_STATUS_DISABLED = 2, Z9_STATUS_OTHER = 3 };
enum z9_fb_field { Z9_FB_REG = 1, Z9_FB_WIDTH = 2, Z9_FB_HEIGHT = 4,
    Z9_FB_STRIDE = 8, Z9_FB_FORMAT = 16 };
enum z9_fb_issue { Z9_FB_MISSING = 1, Z9_FB_STATUS = 2,
    Z9_FB_PIXEL_FORMAT = 4, Z9_FB_GEOMETRY = 8, Z9_FB_RANGE = 16 };
struct z9_region { uint64_t base, size; uint32_t count, present; };
struct z9_fb {
    uint64_t base, size;
    uint32_t fields, width, height, stride, status;
    char format[32];
};
struct z9_fdt_info {
    uint32_t total_size, memory_found, fb_found;
    struct z9_region memory;
    struct z9_fb fb;
};
/* cap is the accessible byte count, not the size claimed in the FDT header.
 * On error the contents of out are unspecified. Reads only from [blob,blob+cap).
 */
int z9_fdt_parse(const void *blob, size_t cap, struct z9_fdt_info *out);
/* Checks internal geometry only. Zero does NOT authorize framebuffer access. */
uint32_t z9_fb_check(const struct z9_fb *fb);

#endif
