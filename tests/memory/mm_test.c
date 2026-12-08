#include "drivers/timer.h"
#include "kernel/log.h"
#include "kernel/panic.h"
#include "kernel/tests.h"
#include "lib/string.h"
#include "mm/heap.h"
#include "mm/pmm.h"
#include "mm/vmm.h"

extern bool test_paging_inspect(void);
extern bool test_paging_walk(void);
extern bool test_paging_flags(void);
extern bool test_paging_fault(void);
extern bool test_paging_check(void);

bool test_memory_subsystems(void)
{
    /* 1. Timer verification */
    uint64_t t0 = timer_get_ticks();
    timer_sleep_ms(50);
    uint64_t t1 = timer_get_ticks();
    KASSERT(t1 > t0);
    klog_ok("test", "Timer ticks advancing (%llu -> %llu, uptime=%llu ms)", t0, t1,
            timer_get_uptime_ms());

    /* 2. PMM page allocation & deallocation */
    uint64_t free_before = pmm_get_free_memory();
    uint32_t p1 = pmm_alloc_page();
    uint32_t p2 = pmm_alloc_page();
    KASSERT(p1 != 0U && p2 != 0U && p1 != p2);
    KASSERT((p1 & (PAGE_SIZE - 1U)) == 0U);
    KASSERT(pmm_get_free_memory() == free_before - 2ULL * PAGE_SIZE);
    pmm_free_page(p2);
    pmm_free_page(p1);
    KASSERT(pmm_get_free_memory() == free_before);
    klog_ok("test", "PMM alloc/free/stats passed");

    /* 3. VMM dynamic mapping, translation & unmapping */
    uint32_t test_virt = 0x20000000U;
    uint32_t test_phys = pmm_alloc_page();
    KASSERT(test_phys != 0U);
    KASSERT(vmm_get_physical_address(test_virt) == 0U);
    KASSERT(vmm_map_page(test_virt, test_phys, VMM_PRESENT | VMM_WRITABLE));
    KASSERT(vmm_get_physical_address(test_virt) == test_phys);
    volatile uint32_t *ptr = (volatile uint32_t *)test_virt;
    *ptr = 0xCAFEBABEU;
    KASSERT(*ptr == 0xCAFEBABEU);
    vmm_unmap_page(test_virt);
    KASSERT(vmm_get_physical_address(test_virt) == 0U);
    pmm_free_page(test_phys);
    klog_ok("test", "VMM map/translate/write/unmap passed");

    /* 4. Kernel Heap kmalloc/kcalloc/krealloc/kfree */
    void *a = kmalloc(128);
    void *b = kcalloc(16, 64);
    KASSERT(a != NULL && b != NULL);
    KASSERT(((uint32_t)a & 15U) == 0U);
    KASSERT(((uint8_t *)b)[0] == 0U && ((uint8_t *)b)[1023] == 0U);
    memset(a, 0xA5, 128);
    a = krealloc(a, 512);
    KASSERT(a != NULL);
    KASSERT(((uint8_t *)a)[0] == 0xA5 && ((uint8_t *)a)[127] == 0xA5);
    kfree(a);
    kfree(b);
    klog_ok("test", "Kernel heap kmalloc/kcalloc/krealloc/kfree passed");

    KASSERT(test_paging_inspect());
    KASSERT(test_paging_walk());
    KASSERT(test_paging_flags());
    KASSERT(test_paging_fault());
    KASSERT(test_paging_check());

    return true;
}
