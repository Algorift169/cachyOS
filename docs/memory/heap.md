# Kernel Heap (`mm/heap/heap.c`)

## Design

- **Virtual Base**: `0x10000000` (`KERNEL_HEAP_START`)
- **Initial Size**: `1 MiB` (`256` 4 KiB pages mapped via `vmm_map_page` + `pmm_alloc_page`)
- **Maximum Size**: `16 MiB` (`0x10FFFFFF`), expanding dynamically on demand.
- **Allocator**: Doubly-linked free-list with 16-byte payload alignment, magic validation (`0xCA5EA901`), block splitting, and bidirectional coalescing on `kfree()`.

## API

- `heap_init()`: Maps the initial 1 MiB heap region and creates the root free block.
- `kmalloc(size)`: First-fit search with block splitting and automatic heap expansion.
- `kcalloc(count, size)`: Overflow-checked zeroed allocation.
- `kfree(ptr)`: Validates block magic, marks free, and coalesces adjacent free blocks.
- `krealloc(ptr, new_size)`: Reuses existing block if large enough, otherwise allocates, copies, and frees.
