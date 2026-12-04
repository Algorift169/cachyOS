# Physical Memory Manager (PMM)

## Design (`mm/pmm/pmm.c`)

- **Page Size**: 4 KiB (`4096` bytes).
- **Allocator**: Static 128 KiB bitmap (`pmm_bitmap`), covering up to 4 GiB (`1,048,576` pages) of 32-bit physical address space.
- **Initialization (`pmm_init(mb2_addr)`)**:
  1. Marks all pages as reserved (`0xFF`).
  2. Parses Multiboot2 Memory Map tag (`type == 6`), marking `MB2_MMAP_AVAILABLE` (`type == 1`) regions below 4 GiB as free.
  3. Reserves low memory (`0x00000000 – 0x00100000`), the kernel image (`_kernel_start .. _kernel_end`, which includes the PMM bitmap in `.bss`), and the Multiboot2 info structure.

## API

- `pmm_alloc_page()`: Scans for the first free bit, marks it used, and returns its 4 KiB-aligned physical address (or `0` on OOM).
- `pmm_free_page(phys_addr)`: Validates alignment and bounds, clears the bit, and increments `pmm_free_pages`.
- `pmm_get_total_memory()` / `pmm_get_free_memory()`: Returns memory statistics in bytes.
