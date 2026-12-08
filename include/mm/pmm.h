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

typedef struct {
    uint32_t frame_size;
    uint32_t total_frames;
    uint32_t used_frames;
    uint32_t free_frames;
    uint32_t highest_frame;
    uint64_t total_memory_bytes;
    uint64_t free_memory_bytes;
    uint64_t alloc_count;
    uint64_t free_count;
} pmm_stats_t;

void pmm_get_stats(pmm_stats_t *out);

#endif /* MM_PMM_H */
