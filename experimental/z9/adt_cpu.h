#ifndef Z9_ADT_CPU_H
#define Z9_ADT_CPU_H
#include <stdint.h>
#include <stddef.h>
/* Full bounded validation before modifying CPU state. Refuses ambiguity,
 * missing or duplicate boot CPU, malformed nodes and placeholder state.
 * CPU inventory and MPIDR affinity semantics must be verified separately. */
int z9_adt_set_boot_cpu(void *adt, size_t size, uint32_t boot_phys);
#endif
