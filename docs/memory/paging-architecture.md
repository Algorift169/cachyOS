# x86_64 Paging Architecture in CachyOS

## Paging Modes
- **4-Level Paging** (`CR4.LA57 = 0`): `PML4 -> PDPT -> PD -> PT` (48-bit virtual addresses).
- **5-Level Paging** (`CR4.LA57 = 1`): `PML5 -> PML4 -> PDPT -> PD -> PT` (57-bit virtual addresses, supported for inspection when enabled).

## Page Sizes
- **4 KiB**: Leaf at `PT` (level 1).
- **2 MiB**: Leaf at `PD` (level 2) with `PS` (bit 7) set.
- **1 GiB**: Leaf at `PDPT` (level 3) with `PS` (bit 7) set.

## Control Registers & Capabilities
- `CR0.PG`, `CR0.WP`: Paging enable and write-protect.
- `CR3`: Page-table root physical address (bits 51:12) and PCID (bits 11:0 when `CR4.PCIDE = 1`).
- `CR4.PSE`, `CR4.PGE`, `CR4.PCIDE`, `CR4.LA57`, `CR4.SMEP`, `CR4.SMAP`: Detected via CPUID and read via `paging_arch_query()`.
- `EFER.NXE`: No-Execute enable, verified against CPUID `0x80000001` EDX[20].
