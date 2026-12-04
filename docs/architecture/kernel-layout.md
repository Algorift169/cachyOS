# Kernel Memory Layout

## Physical & Virtual Address Map (Milestone 1–6)

| Address Range | Region | Mapping |
| :--- | :--- | :--- |
| `0x00000000 – 0x000FFFFF` | Low Memory (IVT, BDA, VGA `0xB8000`, BIOS) | Identity-mapped, PMM reserved |
| `0x00100000 – _kernel_end` | Kernel Image (`.multiboot2`, `.text`, `.rodata`, `.data`, `.bss`) | Identity-mapped, PMM reserved |
| Multiboot2 Info | Bootloader-supplied tags & memory map | Identity-mapped, PMM reserved |
| Remaining RAM `< 256 MiB` | Free physical pages & Page Directory/Tables | Identity-mapped on boot |
| `0x10000000 – 0x10FFFFFF` | Kernel Heap (starts at 1 MiB, expands up to 16 MiB) | Dynamically mapped (`vmm_map_page`) |
| `0x20000000+` | Dynamic VMM test / future kernel mappings | Unmapped unless explicitly mapped |

## Linker Sections (`linker.ld`)

1. `.multiboot2` (8-byte aligned, placed at `0x00100000`)
2. `.text` (4 KiB page-aligned)
3. `.rodata` (4 KiB page-aligned)
4. `.data` (4 KiB page-aligned)
5. `.bss` (4 KiB page-aligned, includes 16 KiB boot stack and 128 KiB PMM bitmap)
