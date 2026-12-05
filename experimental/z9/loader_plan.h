#ifndef Z9_LOADER_PLAN_H
#define Z9_LOADER_PLAN_H
#include <stdint.h>
#include <stddef.h>

#define Z9_MAX_SEGMENTS 32
#define Z9_MAX_EXCLUDES 32
#define Z9_CMDLINE_SIZE 608

struct z9_range { uint64_t base, size; };
struct z9_segment { uint64_t destination, size, source_offset, file_size; };
struct z9_plan {
    uint64_t virt_base, phys_base, mem_size, entry_pa;
    uint64_t adt_pa, adt_offset, adt_size, bootargs_pa, top;
    uint32_t count;
    char cmdline[Z9_CMDLINE_SIZE];
    struct z9_segment segment[Z9_MAX_SEGMENTS];
};
/* Preconditions are supplied by board code, not inferred from FDT fields.
 * All ranges describe real, independently verified physical addresses.
 * No writes occur. The payload and settings must stay immutable afterwards.
 * -1 malformed payload, -2 untrusted/out-of-range memory, -3 overlap.
 */
int z9_plan_payload(const void *payload, size_t len, struct z9_range allow,
                    const struct z9_range *exclude, size_t n_exclude,
                    struct z9_range payload_physical, struct z9_plan *plan);

/* Apply to a caller-supplied mapping of the allowed physical RAM. This does
 * not write boot_args, patch ADT, flush caches, or jump to XNU. Before using
 * on hardware, board code must validate and protect all actual mappings.
 * plan and payload MUST remain unchanged since successful validation. */
int z9_copy_segments(const void *payload, size_t payload_len,
                     const struct z9_plan *plan, void *mapped_ram,
                     struct z9_range mapping);
#endif
