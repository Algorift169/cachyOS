#include "kernel/log.h"
#include "kernel/panic.h"
#include "mm/paging_inspect.h"

bool test_paging_flags(void) {
    paging_entry_flags_t f;

    uint64_t pte = 0x00100000ULL | PTE_BIT_PRESENT | PTE_BIT_WRITABLE |
                   PTE_BIT_ACCESSED | PTE_BIT_DIRTY | PTE_BIT_NX;
    paging_decode_flags(pte, PG_LEVEL_PT, 40U, true, false, &f);
    KASSERT(f.present && f.writable && !f.user && f.accessed && f.dirty &&
            f.nx && !f.huge_page);
    KASSERT(f.phys_addr == 0x00100000ULL);

    uint64_t pde_huge = 0x00200000ULL | PTE_BIT_PRESENT | PTE_BIT_USER |
                        PTE_BIT_PS_PAT;
    paging_decode_flags(pde_huge, PG_LEVEL_PD, 40U, false, false, &f);
    KASSERT(f.present && !f.writable && f.user && f.huge_page && !f.nx);
    KASSERT(f.phys_addr == 0x00200000ULL);

    klog_ok("test", "paging_flags_test passed");
    return true;
}
