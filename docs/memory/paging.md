# 32-bit x86 Paging & Virtual Memory Manager (VMM)

## Architecture (`mm/vmm/vmm.c`, `arch/x86/mm/paging.asm`)

- Two-level 32-bit x86 paging:
  - **Page Directory (PD)**: 1024 entries × 4 bytes = 4 KiB (`kernel_pd_phys`).
  - **Page Tables (PT)**: 1024 entries × 4 bytes = 4 KiB each, mapping 4 MiB per PDE.
  - **Page Size**: 4 KiB (`VMM_PRESENT`, `VMM_WRITABLE`, `VMM_USER`, `VMM_WRITETHROUGH`, `VMM_NOCACHE`).

## Kernel Mapping Strategy

1. `vmm_init()` allocates a 4 KiB Page Directory via `pmm_alloc_page()`.
2. Identity-maps `[0x00000000, min(max_phys, 256 MiB))` with `VMM_PRESENT | VMM_WRITABLE` so the kernel, VGA text buffer (`0xB8000`), Multiboot2 data, and allocated page tables remain directly accessible after `CR0.PG` is enabled.
3. Registers `vmm_handle_page_fault()` on IDT vector `14` (`#PF`) before enabling paging.
4. Loads `CR3` and sets `CR0.PG` (bit 31) via `paging_enable()`.
5. Higher virtual regions (`0x10000000+` for kernel heap, `0x20000000+` for dynamic mappings) are mapped on demand via `vmm_map_page()` and invalidated via `invlpg`.

## Page Fault Handling

`vmm_handle_page_fault()` reads `CR2` and decodes the hardware error code (`present` vs `not-present`, `read` vs `write`, `user` vs `supervisor`, `instruction fetch`) before invoking `kernel_panic()`.
