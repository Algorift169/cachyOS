#include "arch/x86/mm/paging_arch.h"
#include "kernel/log.h"
#include "kernel/panic.h"
#include "mm/paging_inspect.h"

bool test_paging_inspect(void) {
    paging_arch_info_t arch;
    paging_arch_query(&arch);
    KASSERT(arch.paging_enabled);
    KASSERT(arch.paging_levels == 4U || arch.paging_levels == 5U);
    KASSERT(arch.cr3_root_phys != 0ULL);
    KASSERT((arch.cr3_root_phys & 0xFFFULL) == 0ULL);

    paging_stats_t stats;
    paging_collect_stats(&stats);
    KASSERT(stats.present_mappings > 0ULL);
    KASSERT(stats.table_frames > 0ULL);
    KASSERT(stats.virtual_mapped_bytes > 0ULL);

    klog_ok("test", "paging_inspect_test passed (%llu mappings, %llu tables)",
            (unsigned long long)stats.present_mappings,
            (unsigned long long)stats.table_frames);
    return true;
}
