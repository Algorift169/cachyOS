# CachyOS Paging Inspection Subsystem

## Overview
The `pg` command suite provides real-time, read-only inspection of the x86_64 paging hierarchy, hardware control registers, physical frame allocator, and page-fault diagnostics.

## Commands
- `pg status [--help]`: Displays CR0, CR3, CR4, EFER, CPUID capabilities, and active paging mode.
- `pg stats [--help]`: Displays present/absent entry counts, 4 KiB/2 MiB/1 GiB mapping counts, permission breakdowns, and software TLB/map counters.
- `pg map [<start> <end>] [--limit <n>] [--all] [--help]`: Enumerates virtual-to-physical mappings.
- `pg walk [--verbose] <virtual_address> [--help]`: Performs a hardware-format page-table walk with canonicality checking.
- `pg tables [--level <1..5>] [--verbose] [--help]`: Inspects the active page-table hierarchy.
- `pg faults [--history] [--count] [--help]`: Displays recorded page-fault diagnostics.
- `pg frames [--verbose] [--help]`: Displays PMM physical frame statistics.
- `pg check [--verbose] [--level <1..5>] [--help]`: Runs read-only paging integrity checks.

## Known Limitations
- Page-table frames above the 256 MiB identity-mapped window (`VMM_MAX_IDENTITY_ADDR`) are marked `INACCESSIBLE` rather than dereferenced.
- Hardware TLB contents cannot be enumerated directly; only software `INVLPG` and flush operations are counted.
