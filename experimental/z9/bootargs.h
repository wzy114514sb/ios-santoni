#ifndef Z9_BOOTARGS_H
#define Z9_BOOTARGS_H
#include "loader_plan.h"
struct z9_video { uint64_t base, display, row_bytes, width, height, depth; };
/* Produces XNU boot_args v2 in a caller-owned buffer. The video description
 * must be supplied explicitly: zero fields select a tentative headless mode,
 * whose acceptance by this XNU is NOT established. This does not write to
 * physical addresses, validate the ADT, or prove display/memory safety. */
int z9_make_bootargs(const struct z9_plan *plan, const struct z9_video *video,
                     void *out, size_t out_size);
#endif
