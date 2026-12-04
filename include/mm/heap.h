#ifndef MM_HEAP_H
#define MM_HEAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define KERNEL_HEAP_START        0x10000000U
#define KERNEL_HEAP_INITIAL_SIZE (1024U * 1024U)        /* 1 MiB */
#define KERNEL_HEAP_MAX_SIZE     (16U * 1024U * 1024U)  /* 16 MiB */

typedef struct {
    size_t total_bytes;
    size_t used_bytes;
    size_t free_bytes;
    uint32_t block_count;
} heap_stats_t;

bool heap_init(void);
void *kmalloc(size_t size);
void *kcalloc(size_t count, size_t size);
void kfree(void *ptr);
void *krealloc(void *ptr, size_t new_size);
void heap_get_stats(heap_stats_t *stats);

#endif /* MM_HEAP_H */
