#include "mm/heap.h"
#include "arch/x86/io.h"
#include "kernel/log.h"
#include "kernel/panic.h"
#include "lib/string.h"
#include "mm/pmm.h"
#include "mm/vmm.h"

#define HEAP_MAGIC 0xCA5EA901U
#define HEAP_ALIGN 16U

typedef struct heap_block
{
    uint32_t magic;
    uint32_t is_free;
    size_t size; /* Payload size in bytes */
    struct heap_block *prev;
    struct heap_block *next;
    uint32_t reserved; /* Pad header to 24 bytes (16-byte aligned with 8-byte pad if needed) */
} heap_block_t;

#define HEAP_HEADER_SIZE ((sizeof(heap_block_t) + (HEAP_ALIGN - 1U)) & ~(HEAP_ALIGN - 1U))

static heap_block_t *heap_head = NULL;
static uint32_t heap_mapped_end = KERNEL_HEAP_START;

static inline size_t align_up(size_t n)
{
    return (n + (HEAP_ALIGN - 1U)) & ~(HEAP_ALIGN - 1U);
}

static bool heap_expand(size_t extra_bytes)
{
    uint32_t new_end = PAGE_ALIGN_UP(heap_mapped_end + (uint32_t)extra_bytes);
    if (new_end - KERNEL_HEAP_START > KERNEL_HEAP_MAX_SIZE)
    {
        return false;
    }

    uint32_t old_end = heap_mapped_end;
    for (uint32_t vaddr = old_end; vaddr < new_end; vaddr += PAGE_SIZE)
    {
        uint32_t phys = pmm_alloc_page();
        if (phys == 0U || !vmm_map_page(vaddr, phys, VMM_PRESENT | VMM_WRITABLE))
        {
            if (phys != 0U)
            {
                pmm_free_page(phys);
            }
            for (uint32_t rollback = old_end; rollback < vaddr; rollback += PAGE_SIZE)
            {
                uint32_t p = vmm_get_physical_address(rollback);
                vmm_unmap_page(rollback);
                if (p != 0U)
                {
                    pmm_free_page(p);
                }
            }
            return false;
        }
    }

    /* Append newly mapped region as a free block and coalesce with tail if free */
    heap_block_t *tail = heap_head;
    while (tail != NULL && tail->next != NULL)
    {
        tail = tail->next;
    }

    heap_block_t *new_block = (heap_block_t *)old_end;
    new_block->magic = HEAP_MAGIC;
    new_block->is_free = 1U;
    new_block->size = (size_t)(new_end - old_end) - HEAP_HEADER_SIZE;
    new_block->prev = tail;
    new_block->next = NULL;

    if (tail != NULL)
    {
        tail->next = new_block;
        if (tail->is_free)
        {
            tail->size += HEAP_HEADER_SIZE + new_block->size;
            tail->next = NULL;
        }
    }
    else
    {
        heap_head = new_block;
    }

    heap_mapped_end = new_end;
    return true;
}

bool heap_init(void)
{
    heap_head = NULL;
    heap_mapped_end = KERNEL_HEAP_START;

    if (!heap_expand(KERNEL_HEAP_INITIAL_SIZE))
    {
        klog_error("heap", "Failed to initialize kernel heap");
        return false;
    }

    klog_ok("heap", "Kernel heap initialized @ 0x%08x (%u KiB)", KERNEL_HEAP_START,
            (heap_mapped_end - KERNEL_HEAP_START) / 1024U);
    return true;
}

static void split_block(heap_block_t *block, size_t needed)
{
    if (block->size < needed + HEAP_HEADER_SIZE + HEAP_ALIGN)
    {
        return;
    }
    uint8_t *base = (uint8_t *)block;
    heap_block_t *rem = (heap_block_t *)(base + HEAP_HEADER_SIZE + needed);
    rem->magic = HEAP_MAGIC;
    rem->is_free = 1U;
    rem->size = block->size - needed - HEAP_HEADER_SIZE;
    rem->prev = block;
    rem->next = block->next;

    if (block->next != NULL)
    {
        block->next->prev = rem;
    }
    block->next = rem;
    block->size = needed;
}

void *kmalloc(size_t size)
{
    if (size == 0U || heap_head == NULL)
    {
        return NULL;
    }

    size_t needed = align_up(size);
    uint32_t flags = cpu_irq_save();

    heap_block_t *curr = heap_head;
    while (curr != NULL)
    {
        if (curr->magic != HEAP_MAGIC)
        {
            cpu_irq_restore(flags);
            PANIC("Heap corruption detected at 0x%08x", (uint32_t)curr);
        }
        if (curr->is_free && curr->size >= needed)
        {
            split_block(curr, needed);
            curr->is_free = 0U;
            cpu_irq_restore(flags);
            return (void *)((uint8_t *)curr + HEAP_HEADER_SIZE);
        }
        curr = curr->next;
    }

    /* Try expanding the heap */
    size_t grow = needed + HEAP_HEADER_SIZE;
    if (grow < PAGE_SIZE * 16U)
    {
        grow = PAGE_SIZE * 16U;
    }
    if (!heap_expand(grow))
    {
        cpu_irq_restore(flags);
        return NULL;
    }

    /* Retry once after expansion */
    curr = heap_head;
    while (curr != NULL)
    {
        if (curr->is_free && curr->size >= needed)
        {
            split_block(curr, needed);
            curr->is_free = 0U;
            cpu_irq_restore(flags);
            return (void *)((uint8_t *)curr + HEAP_HEADER_SIZE);
        }
        curr = curr->next;
    }

    cpu_irq_restore(flags);
    return NULL;
}

void *kcalloc(size_t count, size_t size)
{
    if (count == 0U || size == 0U)
    {
        return NULL;
    }
    if (count > ((size_t)-1) / size)
    {
        return NULL;
    }
    size_t total = count * size;
    void *ptr = kmalloc(total);
    if (ptr != NULL)
    {
        memset(ptr, 0, total);
    }
    return ptr;
}

void kfree(void *ptr)
{
    if (ptr == NULL)
    {
        return;
    }

    uint32_t flags = cpu_irq_save();
    heap_block_t *block = (heap_block_t *)((uint8_t *)ptr - HEAP_HEADER_SIZE);

    if (block->magic != HEAP_MAGIC)
    {
        cpu_irq_restore(flags);
        PANIC("kfree: invalid pointer or corrupted heap @ 0x%08x", (uint32_t)ptr);
    }

    block->is_free = 1U;

    /* Coalesce with next block if free */
    if (block->next != NULL && block->next->is_free)
    {
        heap_block_t *next = block->next;
        block->size += HEAP_HEADER_SIZE + next->size;
        block->next = next->next;
        if (next->next != NULL)
        {
            next->next->prev = block;
        }
    }

    /* Coalesce with previous block if free */
    if (block->prev != NULL && block->prev->is_free)
    {
        heap_block_t *prev = block->prev;
        prev->size += HEAP_HEADER_SIZE + block->size;
        prev->next = block->next;
        if (block->next != NULL)
        {
            block->next->prev = prev;
        }
    }

    cpu_irq_restore(flags);
}

void *krealloc(void *ptr, size_t new_size)
{
    if (ptr == NULL)
    {
        return kmalloc(new_size);
    }
    if (new_size == 0U)
    {
        kfree(ptr);
        return NULL;
    }

    heap_block_t *block = (heap_block_t *)((uint8_t *)ptr - HEAP_HEADER_SIZE);
    if (block->magic != HEAP_MAGIC)
    {
        PANIC("krealloc: invalid pointer @ 0x%08x", (uint32_t)ptr);
    }

    size_t aligned = align_up(new_size);
    if (block->size >= aligned)
    {
        return ptr;
    }

    void *new_ptr = kmalloc(new_size);
    if (new_ptr == NULL)
    {
        return NULL;
    }
    memcpy(new_ptr, ptr, block->size < new_size ? block->size : new_size);
    kfree(ptr);
    return new_ptr;
}

void heap_get_stats(heap_stats_t *stats)
{
    if (stats == NULL)
    {
        return;
    }
    memset(stats, 0, sizeof(heap_stats_t));
    uint32_t flags = cpu_irq_save();
    stats->total_bytes = (size_t)(heap_mapped_end - KERNEL_HEAP_START);
    heap_block_t *curr = heap_head;
    while (curr != NULL)
    {
        stats->block_count++;
        if (curr->is_free)
        {
            stats->free_bytes += curr->size;
        }
        else
        {
            stats->used_bytes += curr->size;
        }
        curr = curr->next;
    }
    cpu_irq_restore(flags);
}
