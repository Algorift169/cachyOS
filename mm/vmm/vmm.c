#include "mm/vmm.h"
#include "arch/x86/io.h"
#include "kernel/log.h"
#include "kernel/panic.h"
#include "lib/string.h"
#include "mm/pmm.h"

#define VMM_MAX_IDENTITY_ADDR 0x10000000U /* 256 MiB */

static uint32_t *kernel_pd = NULL;
static uint32_t kernel_pd_phys = 0;

extern void paging_enable(uint32_t page_directory_phys);

static inline uint32_t pd_index(uint32_t virt) {
    return (virt >> 22U) & 0x3FFU;
}

static inline uint32_t pt_index(uint32_t virt) {
    return (virt >> 12U) & 0x3FFU;
}

void vmm_handle_page_fault(registers_t *regs) {
    uint32_t cr2 = cpu_read_cr2();
    uint32_t err = regs->err_code;

    klog_error("vmm", "PAGE FAULT at EIP=0x%08x, CR2=0x%08x (err=0x%08x)",
               regs->eip, cr2, err);
    klog_error("vmm", "  Cause: %s | Access: %s | Mode: %s | InstrFetch: %s",
               (err & 0x01U) ? "protection" : "not-present",
               (err & 0x02U) ? "write" : "read",
               (err & 0x04U) ? "user" : "supervisor",
               (err & 0x10U) ? "yes" : "no");

    PANIC("Unhandled Page Fault at virtual address 0x%08x (EIP=0x%08x)", cr2,
          regs->eip);
}

bool vmm_map_page(uint32_t virt, uint32_t phys, uint32_t flags) {
    if (kernel_pd == NULL) {
        return false;
    }

    uint32_t pdi = pd_index(virt);
    uint32_t pti = pt_index(virt);
    uint32_t *pt = NULL;

    if ((kernel_pd[pdi] & VMM_PRESENT) == 0U) {
        uint32_t pt_phys = pmm_alloc_page();
        if (pt_phys == 0U) {
            klog_error("vmm", "Out of physical memory allocating page table");
            return false;
        }
        pt = (uint32_t *)pt_phys;
        memset(pt, 0, PAGE_SIZE);

        uint32_t pde_flags = VMM_PRESENT | VMM_WRITABLE;
        if (flags & VMM_USER) {
            pde_flags |= VMM_USER;
        }
        kernel_pd[pdi] = (pt_phys & VMM_ADDR_MASK) | pde_flags;
    } else {
        pt = (uint32_t *)(kernel_pd[pdi] & VMM_ADDR_MASK);
        if ((flags & VMM_USER) != 0U) {
            kernel_pd[pdi] |= VMM_USER;
        }
    }

    pt[pti] = (phys & VMM_ADDR_MASK) | (flags & 0xFFFU) | VMM_PRESENT;
    cpu_invlpg(virt);
    return true;
}

void vmm_unmap_page(uint32_t virt) {
    if (kernel_pd == NULL) {
        return;
    }

    uint32_t pdi = pd_index(virt);
    if ((kernel_pd[pdi] & VMM_PRESENT) == 0U) {
        return;
    }

    uint32_t *pt = (uint32_t *)(kernel_pd[pdi] & VMM_ADDR_MASK);
    uint32_t pti = pt_index(virt);
    pt[pti] = 0U;
    cpu_invlpg(virt);
}

uint32_t vmm_get_physical_address(uint32_t virt) {
    if (kernel_pd == NULL) {
        return 0U;
    }

    uint32_t pdi = pd_index(virt);
    if ((kernel_pd[pdi] & VMM_PRESENT) == 0U) {
        return 0U;
    }

    const uint32_t *pt = (const uint32_t *)(kernel_pd[pdi] & VMM_ADDR_MASK);
    uint32_t pti = pt_index(virt);
    if ((pt[pti] & VMM_PRESENT) == 0U) {
        return 0U;
    }

    return (pt[pti] & VMM_ADDR_MASK) | (virt & 0xFFFU);
}

uint32_t vmm_get_kernel_pd_phys(void) {
    return kernel_pd_phys;
}

bool vmm_init(void) {
    kernel_pd_phys = pmm_alloc_page();
    if (kernel_pd_phys == 0U) {
        klog_error("vmm", "Failed to allocate kernel page directory");
        return false;
    }

    kernel_pd = (uint32_t *)kernel_pd_phys;
    memset(kernel_pd, 0, PAGE_SIZE);

    uint32_t id_limit = PAGE_ALIGN_UP(pmm_get_max_phys_addr());
    if (id_limit < 0x01000000U) {
        id_limit = 0x01000000U; /* Minimum 16 MiB identity map */
    }
    if (id_limit > VMM_MAX_IDENTITY_ADDR) {
        id_limit = VMM_MAX_IDENTITY_ADDR;
    }

    /* Identity-map [0, id_limit) so kernel, VGA, Multiboot2, and page tables remain accessible */
    for (uint32_t addr = 0U; addr < id_limit; addr += PAGE_SIZE) {
        if (!vmm_map_page(addr, addr, VMM_PRESENT | VMM_WRITABLE)) {
            klog_error("vmm", "Failed identity mapping at 0x%08x", addr);
            return false;
        }
    }

    isr_register_handler(EXC_PAGE_FAULT, vmm_handle_page_fault);
    paging_enable(kernel_pd_phys);

    klog_ok("vmm", "32-bit paging enabled (PD @ 0x%08x, identity 0..%u MiB)",
            kernel_pd_phys, id_limit >> 20U);
    return true;
}
