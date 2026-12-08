# Page Fault Diagnostics

## Interrupt Vector 14 (#PF)
When a page fault occurs, `vmm_handle_page_fault()` reads `CR2` (the faulting linear address) and `regs->err_code`, records the event into a bounded 16-entry ring buffer via `paging_fault_record()`, logs the fault, and preserves the kernel panic behavior for unrecoverable faults.

## Error Code Decoding
- Bit 0 (`P`): 0 = Non-present page, 1 = Protection violation
- Bit 1 (`W/R`): 0 = Read, 1 = Write
- Bit 2 (`U/S`): 0 = Supervisor, 1 = User
- Bit 3 (`RSVD`): Reserved bit violation
- Bit 4 (`I/D`): Instruction fetch
- Bit 5 (`PK`): Protection-key violation
- Bit 15 (`SGX`): SGX-related fault
