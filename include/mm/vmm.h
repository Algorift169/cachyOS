#ifndef MM_VMM_H
#define MM_VMM_H

#include "arch/x86/isr.h"
#include <stdbool.h>
#include <stdint.h>

#define VMM_PRESENT      0x001U
#define VMM_WRITABLE     0x002U
#define VMM_USER         0x004U
#define VMM_WRITETHROUGH 0x008U
#define VMM_NOCACHE      0x010U

#define VMM_ENTRIES_PER_TABLE 1024U
#define VMM_ADDR_MASK         0xFFFFF000U

bool vmm_init(void);
bool vmm_map_page(uint32_t virt, uint32_t phys, uint32_t flags);
void vmm_unmap_page(uint32_t virt);
uint32_t vmm_get_physical_address(uint32_t virt);
void vmm_handle_page_fault(registers_t *regs);
uint32_t vmm_get_kernel_pd_phys(void);

#endif /* MM_VMM_H */
