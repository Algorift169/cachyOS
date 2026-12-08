#include "mm/pmm.h"
#include "kernel/log.h"
#include "kernel/multiboot2.h"
#include "lib/string.h"

/* 128 KiB bitmap covers up to 4 GiB of physical memory (1,048,576 4 KiB pages) */
#define PMM_MAX_PAGES (1024U * 1024U)
#define PMM_BITMAP_SIZE (PMM_MAX_PAGES / 8U)

static uint8_t pmm_bitmap[PMM_BITMAP_SIZE];
static uint32_t pmm_total_pages = 0;
static uint32_t pmm_free_pages = 0;
static uint32_t pmm_highest_page = 0;
static uint64_t pmm_alloc_count = 0;
static uint64_t pmm_free_count = 0;

extern uint32_t _kernel_start;
extern uint32_t _kernel_end;

static inline void bitmap_set(uint32_t page_idx)
{
    pmm_bitmap[page_idx >> 3U] |= (uint8_t)(1U << (page_idx & 7U));
}

static inline void bitmap_clear(uint32_t page_idx)
{
    pmm_bitmap[page_idx >> 3U] &= (uint8_t)~(1U << (page_idx & 7U));
}

static inline bool bitmap_test(uint32_t page_idx)
{
    return (pmm_bitmap[page_idx >> 3U] & (uint8_t)(1U << (page_idx & 7U))) != 0;
}

static void pmm_mark_region_free(uint32_t start_addr, uint32_t end_addr)
{
    uint32_t start_page = PAGE_ALIGN_UP(start_addr) / PAGE_SIZE;
    uint32_t end_page = PAGE_ALIGN_DOWN(end_addr) / PAGE_SIZE;

    if (end_page > PMM_MAX_PAGES)
    {
        end_page = PMM_MAX_PAGES;
    }
    for (uint32_t p = start_page; p < end_page; p++)
    {
        if (bitmap_test(p))
        {
            bitmap_clear(p);
            pmm_free_pages++;
            pmm_total_pages++;
        }
        if (p + 1U > pmm_highest_page)
        {
            pmm_highest_page = p + 1U;
        }
    }
}

void pmm_reserve_range(uint32_t start_addr, uint32_t end_addr)
{
    if (end_addr <= start_addr)
    {
        return;
    }
    uint32_t start_page = PAGE_ALIGN_DOWN(start_addr) / PAGE_SIZE;
    uint32_t end_page = PAGE_ALIGN_UP(end_addr) / PAGE_SIZE;

    if (end_page > PMM_MAX_PAGES)
    {
        end_page = PMM_MAX_PAGES;
    }
    for (uint32_t p = start_page; p < end_page; p++)
    {
        if (!bitmap_test(p))
        {
            bitmap_set(p);
            if (pmm_free_pages > 0)
            {
                pmm_free_pages--;
            }
        }
    }
}

bool pmm_init(uint32_t mb2_addr)
{
    if (mb2_addr == 0U || (mb2_addr & 7U) != 0U)
    {
        klog_error("pmm", "Invalid Multiboot2 info address: 0x%08x", mb2_addr);
        return false;
    }

    /* Mark all pages reserved by default */
    memset(pmm_bitmap, 0xFF, sizeof(pmm_bitmap));
    pmm_total_pages = 0;
    pmm_free_pages = 0;
    pmm_highest_page = 0;

    const mb2_info_t *info = (const mb2_info_t *)mb2_addr;
    const uint8_t *ptr = (const uint8_t *)(mb2_addr + sizeof(mb2_info_t));
    const uint8_t *end = (const uint8_t *)(mb2_addr + info->total_size);
    bool found_mmap = false;

    while (ptr < end)
    {
        const mb2_tag_t *tag = (const mb2_tag_t *)ptr;
        if (tag->type == MB2_TAG_END)
        {
            break;
        }
        if (tag->type == MB2_TAG_MMAP)
        {
            found_mmap = true;
            const mb2_tag_mmap_t *mmap = (const mb2_tag_mmap_t *)tag;
            const uint8_t *entry_ptr = ptr + sizeof(mb2_tag_mmap_t);
            const uint8_t *mmap_end = ptr + tag->size;

            while (entry_ptr + mmap->entry_size <= mmap_end)
            {
                const mb2_mmap_entry_t *e = (const mb2_mmap_entry_t *)entry_ptr;
                if (e->type == MB2_MMAP_AVAILABLE && e->addr < 0x100000000ULL)
                {
                    uint64_t region_end = e->addr + e->len;
                    if (region_end > 0x100000000ULL)
                    {
                        region_end = 0x100000000ULL;
                    }
                    if (region_end > e->addr)
                    {
                        pmm_mark_region_free((uint32_t)e->addr, (uint32_t)region_end);
                    }
                }
                entry_ptr += mmap->entry_size;
            }
        }
        uint32_t aligned_size = (tag->size + 7U) & ~7U;
        if (aligned_size == 0U)
        {
            break;
        }
        ptr += aligned_size;
    }

    if (!found_mmap || pmm_total_pages == 0U)
    {
        klog_error("pmm", "No usable Multiboot2 memory map found");
        return false;
    }

    /* Reserve low memory (< 1 MiB): IVT, BDA, VGA, BIOS */
    pmm_reserve_range(0x00000000U, 0x00100000U);

    /* Reserve kernel image (includes .bss and PMM bitmap) */
    pmm_reserve_range((uint32_t)&_kernel_start, (uint32_t)&_kernel_end);

    /* Reserve Multiboot2 info structure while needed */
    pmm_reserve_range(mb2_addr, mb2_addr + info->total_size);

    klog_ok("pmm", "PMM initialized: total=%llu MiB, free=%llu MiB (%u pages)",
            pmm_get_total_memory() / (1024ULL * 1024ULL),
            pmm_get_free_memory() / (1024ULL * 1024ULL), pmm_free_pages);
    return true;
}

uint32_t pmm_alloc_page(void)
{
    uint32_t max_bytes = (pmm_highest_page + 7U) / 8U;
    for (uint32_t i = 0; i < max_bytes; i++)
    {
        if (pmm_bitmap[i] == 0xFFU)
        {
            continue;
        }
        for (uint32_t bit = 0; bit < 8U; bit++)
        {
            uint32_t page = (i << 3U) + bit;
            if (page >= pmm_highest_page)
            {
                return 0;
            }
            if (!bitmap_test(page))
            {
                bitmap_set(page);
                if (pmm_free_pages > 0)
                {
                    pmm_free_pages--;
                }
                pmm_alloc_count++;
                return page * PAGE_SIZE;
            }
        }
    }
    return 0;
}

void pmm_free_page(uint32_t phys_addr)
{
    if ((phys_addr & (PAGE_SIZE - 1U)) != 0U)
    {
        return;
    }
    uint32_t page = phys_addr / PAGE_SIZE;
    if (page == 0U || page >= pmm_highest_page)
    {
        return;
    }
    if (bitmap_test(page))
    {
        bitmap_clear(page);
        pmm_free_pages++;
        pmm_free_count++;
    }
}

uint64_t pmm_get_total_memory(void)
{
    return (uint64_t)pmm_total_pages * PAGE_SIZE;
}

uint64_t pmm_get_free_memory(void)
{
    return (uint64_t)pmm_free_pages * PAGE_SIZE;
}

uint32_t pmm_get_max_phys_addr(void)
{
    if (pmm_highest_page >= PMM_MAX_PAGES)
    {
        return 0xFFFFF000U;
    }
    return pmm_highest_page * PAGE_SIZE;
}

void pmm_get_stats(pmm_stats_t *out)
{
    if (!out)
    {
        return;
    }
    out->frame_size = PAGE_SIZE;
    out->total_frames = pmm_total_pages;
    out->free_frames = pmm_free_pages;
    out->used_frames = (pmm_total_pages > pmm_free_pages) ? (pmm_total_pages - pmm_free_pages) : 0U;
    out->highest_frame = pmm_highest_page;
    out->total_memory_bytes = (uint64_t)pmm_total_pages * PAGE_SIZE;
    out->free_memory_bytes = (uint64_t)pmm_free_pages * PAGE_SIZE;
    out->alloc_count = pmm_alloc_count;
    out->free_count = pmm_free_count;
}
