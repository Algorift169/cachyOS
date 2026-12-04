# Process Management (`kernel/process/`)

## Overview

CachyOS manages kernel execution contexts (Ring 0) using a fixed-capacity Process Control Block (PCB) table (`PROCESS_MAX_PROCS = 32`) defined in [include/kernel/process.h](file:///home/israfil/Desktop/cachyOS/include/kernel/process.h) and implemented across [kernel/process/pcb.c](file:///home/israfil/Desktop/cachyOS/kernel/process/pcb.c) and [kernel/process/process.c](file:///home/israfil/Desktop/cachyOS/kernel/process/process.c).

## Process Control Block (`pcb_t`)

- **Identity**: `pid` (monotonically allocated, unique), `ppid`, `name[32]`, `in_use`, `is_idle`.
- **Execution**: `state`, `cpu_context_t context`, `kernel_stack_base`, `kernel_stack_top` (16-byte aligned), `kernel_stack_size` (16 KiB allocated via `kmalloc`), `entry_point`, `arg`, `page_dir_phys`, `privilege_ring`.
- **Scheduling**: `priority`, `base_priority`, `age_ticks`, `arrival_tick`, `burst_estimate`, `remaining_burst`, `executed_ticks`, `waiting_ticks`, `turnaround_ticks`, `response_ticks`, `first_start_tick`, `last_scheduled_tick`, `has_started`, `quantum_remaining`.
- **Management**: `exit_code`, `creation_tick`, `termination_tick`, `context_switches`.

## Process States & Transitions

```text
PROC_NEW ──► PROC_READY ◄──► PROC_RUNNING
                 │               │
                 ▼               ▼
            PROC_BLOCKED ──► PROC_TERMINATED
```

All transitions are validated by `pcb_is_valid_transition()` in `kernel/process/pcb.c`; invalid transitions (such as `NEW -> RUNNING` or `TERMINATED -> READY`) are rejected.

## Safe Startup & Termination

- New processes start in `process_entry_trampoline()`, which enables interrupts (`sti`), invokes `entry_point(arg)`, and calls `process_terminate(pid, 0)` + `scheduler_schedule()` if the function returns.
- Terminated processes' 16 KiB kernel stacks are freed safely by `process_reap_terminated()` from outside the terminated process's own stack.
