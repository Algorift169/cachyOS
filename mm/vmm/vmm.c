#include "mm/vmm.h"
#include "arch/x86/io.h"
#include "kernel/log.h"
#include "kernel/panic.h"
#include "lib/string.h"
#include "mm/paging_inspect.h"
#include "mm/pmm.h"

#define VMM_MAX_IDENTITY_ADDR 0x10000000ULL /* 256 MiB */

static uint64_t *kernel_pml4 = NULL;
static uint64_t kernel_pml4_phys = 0ULL;

extern void paging_enable(uint64_t pml4_phys);

static inline uint32_t pml4_index(uint64_t virt) {
    return (uint32_t)((virt >> 39U) & 0x1FFU);
}

static inline uint32_t pdpt_index(uint64_t virt) {
    return (uint32_t)((virt >> 30U) & 0x1FFU);
}

static inline uint32_t pd_index(uint64_t virt) {
    return (uint32_t)((virt >> 21U) & 0x1FFU);
}

static inline uint32_t pt_index(uint64_t virt) {
    return (uint32_t)((virt >> 12U) & 0x1FFU);
}

static uint64_t *get_or_alloc_table(uint64_t *parent, uint32_t idx,
                                    uint64_t flags, bool alloc) {
    if ((parent[idx] & VMM_PRESENT) != 0ULL) {
        return (uint64_t *)(uintptr_t)(parent[idx] & VMM_ADDR_MASK);
    }
    if (!alloc) {
        return NULL;
    }
    uint64_t tbl_phys = (uint64_t)pmm_alloc_page();
    if (tbl_phys == 0ULL) {
        klog_error("vmm", "Out of physical memory allocating page table");
        return NULL;
    }
    uint64_t *tbl = (uint64_t *)(uintptr_t)tbl_phys;
    memset(tbl, 0, PAGE_SIZE);

    uint64_t entry_flags = VMM_PRESENT | VMM_WRITABLE;
    if (flags & VMM_USER) {
        entry_flags |= VMM_USER;
    }
    parent[idx] = (tbl_phys & VMM_ADDR_MASK) | entry_flags;
    return tbl;
}

void vmm_handle_page_fault(registers_t *regs) {
    uint64_t cr2 = cpu_read_cr2();
    uint64_t err = regs->err_code;

    paging_fault_record(cr2, regs);

    klog_error("vmm", "PAGE FAULT at RIP=0x%llx, CR2=0x%llx (err=0x%llx)",
               (unsigned long long)regs->rip, (unsigned long long)cr2,
               (unsigned long long)err);
    klog_error("vmm", "  Cause: %s | Access: %s | Mode: %s | InstrFetch: %s",
               (err & 0x01U) ? "protection" : "not-present",
               (err & 0x02U) ? "write" : "read",
               (err & 0x04U) ? "user" : "supervisor",
               (err & 0x10U) ? "yes" : "no");

    PANIC("Unhandled Page Fault at virtual address 0x%llx (RIP=0x%llx)",
          (unsigned long long)cr2, (unsigned long long)regs->rip);
}

bool vmm_map_page(uint64_t virt, uint64_t phys, uint64_t flags) {
    if (kernel_pml4 == NULL) {
        return false;
    }

    uint64_t *pdpt = get_or_alloc_table(kernel_pml4, pml4_index(virt), flags, true);
    if (pdpt == NULL) {
        return false;
    }
    uint64_t *pd = get_or_alloc_table(pdpt, pdpt_index(virt), flags, true);
    if (pd == NULL) {
        return false;
    }
    uint64_t *pt = get_or_alloc_table(pd, pd_index(virt), flags, true);
    if (pt == NULL) {
        return false;
    }

    uint32_t pti = pt_index(virt);
    pt[pti] = (phys & VMM_ADDR_MASK) | (flags & 0xFFFULL) | VMM_PRESENT;
    cpu_invlpg(virt);
    paging_sw_inc_map();
    paging_sw_inc_invlpg();
    return true;
}

void vmm_unmap_page(uint64_t virt) {
    if (kernel_pml4 == NULL) {
        return;
    }
    uint64_t *pdpt = get_or_alloc_table(kernel_pml4, pml4_index(virt), 0ULL, false);
    if (pdpt == NULL) {
        return;
    }
    uint64_t *pd = get_or_alloc_table(pdpt, pdpt_index(virt), 0ULL, false);
    if (pd == NULL) {
        return;
    }
    uint64_t *pt = get_or_alloc_table(pd, pd_index(virt), 0ULL, false);
    if (pt == NULL) {
        return;
    }

    pt[pt_index(virt)] = 0ULL;
    cpu_invlpg(virt);
    paging_sw_inc_unmap();
    paging_sw_inc_invlpg();
}

uint64_t vmm_get_physical_address(uint64_t virt) {
    if (kernel_pml4 == NULL) {
        return 0ULL;
    }
    uint64_t *pdpt = get_or_alloc_table(kernel_pml4, pml4_index(virt), 0ULL, false);
    if (pdpt == NULL) {
        return 0ULL;
    }
    uint64_t *pd = get_or_alloc_table(pdpt, pdpt_index(virt), 0ULL, false);
    if (pd == NULL) {
        return 0ULL;
    }
    uint64_t *pt = get_or_alloc_table(pd, pd_index(virt), 0ULL, false);
    if (pt == NULL) {
        return 0ULL;
    }

    uint64_t entry = pt[pt_index(virt)];
    if ((entry & VMM_PRESENT) == 0ULL) {
        return 0ULL;
    }
    return (entry & VMM_ADDR_MASK) | (virt & 0xFFFULL);
}

uint64_t vmm_get_kernel_pd_phys(void) {
    return kernel_pml4_phys;
}

bool vmm_init(void) {
    kernel_pml4_phys = (uint64_t)pmm_alloc_page();
    if (kernel_pml4_phys == 0ULL) {
        klog_error("vmm", "Failed to allocate kernel PML4");
        return false;
    }

    kernel_pml4 = (uint64_t *)(uintptr_t)kernel_pml4_phys;
    memset(kernel_pml4, 0, PAGE_SIZE);

    /* Identity-map 0..256 MiB for kernel, MMIO, VGA, and heap */
    for (uint64_t addr = 0ULL; addr < VMM_MAX_IDENTITY_ADDR; addr += PAGE_SIZE) {
        if (!vmm_map_page(addr, addr, VMM_PRESENT | VMM_WRITABLE)) {
            klog_error("vmm", "Failed to identity-map 0x%llx",
                       (unsigned long long)addr);
            return false;
        }
    }

    isr_register_handler(EXC_PAGE_FAULT, vmm_handle_page_fault);
    paging_enable(kernel_pml4_phys);

    klog_ok("vmm", "64-bit 4-level paging enabled (PML4 @ 0x%llx, identity 0..256 MiB)",
            (unsigned long long)kernel_pml4_phys);
    return true;
}
