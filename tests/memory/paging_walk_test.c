#include "kernel/log.h"
#include "kernel/panic.h"
#include "mm/paging_inspect.h"

bool test_paging_walk(void) {
    paging_walk_result_t r;

    /* Valid 4 KiB kernel mapping with offset */
    KASSERT(paging_walk_active(0x00100123ULL, &r));
    KASSERT(r.status == PG_WALK_VALID);
    KASSERT(r.phys_addr == 0x00100123ULL);
    KASSERT(r.page_size == 4096ULL);

    /* Non-present address */
    KASSERT(!paging_walk_active(0x0000400000000000ULL, &r));
    KASSERT(r.status == PG_WALK_NOT_PRESENT);

    /* Non-canonical address */
    KASSERT(!paging_walk_active(0x123456789ABCDEF0ULL, &r));
    KASSERT(r.status == PG_WALK_NON_CANONICAL);

    klog_ok("test", "paging_walk_test passed");
    return true;
}
