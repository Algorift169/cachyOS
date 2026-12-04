#ifndef MM_PMM_H
#define MM_PMM_H

#include <stdbool.h>
#include <stdint.h>

#define PAGE_SIZE 4096U

#define PAGE_ALIGN_DOWN(addr) ((addr) & ~(PAGE_SIZE - 1U))
#define PAGE_ALIGN_UP(addr)   (((addr) + PAGE_SIZE - 1U) & ~(PAGE_SIZE - 1U))

bool pmm_init(uint32_t mb2_addr);
uint32_t pmm_alloc_page(void);
void pmm_free_page(uint32_t phys_addr);
void pmm_reserve_range(uint32_t start_addr, uint32_t end_addr);
uint64_t pmm_get_total_memory(void);
uint64_t pmm_get_free_memory(void);
uint32_t pmm_get_max_phys_addr(void);

#endif /* MM_PMM_H */
