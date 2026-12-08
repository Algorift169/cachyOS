#ifndef MM_VMM_H
#define MM_VMM_H

#include "arch/x86/isr.h"
#include <stdbool.h>
#include <stdint.h>

#define VMM_PRESENT      0x001ULL
#define VMM_WRITABLE     0x002ULL
#define VMM_USER         0x004ULL
#define VMM_WRITETHROUGH 0x008ULL
#define VMM_NOCACHE      0x010ULL

#define VMM_ENTRIES_PER_TABLE 512U
#define VMM_ADDR_MASK         0x000FFFFFFFFFF000ULL

bool vmm_init(void);
bool vmm_map_page(uint64_t virt, uint64_t phys, uint64_t flags);
void vmm_unmap_page(uint64_t virt);
uint64_t vmm_get_physical_address(uint64_t virt);
void vmm_handle_page_fault(registers_t *regs);
uint64_t vmm_get_kernel_pd_phys(void);

#endif /* MM_VMM_H */
