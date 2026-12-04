# Shortest Remaining Time First (SRTF)

- **File**: [kernel/scheduler/algorithms/srtf.c](file:///home/israfil/Desktop/cachyOS/kernel/scheduler/algorithms/srtf.c)
- **Type**: Preemptive (`preemptive = true`).
- **Selection Rule**: Selects the `PROC_READY` process with the smallest `remaining_burst`.
- **Tie-Breaking**: Earlier `arrival_tick` first, then lower `pid`.
- **Preemption**: Preempts the currently running non-idle process on `scheduler_add_process()` or `scheduler_on_tick()` whenever a `READY` process has `candidate->remaining_burst < current->remaining_burst`.
- **Accounting**: `scheduler_on_tick()` decrements `current->remaining_burst` on every timer tick.
