# Shortest Job First (SJF)

- **File**: [kernel/scheduler/algorithms/sjf.c](file:///home/israfil/Desktop/cachyOS/kernel/scheduler/algorithms/sjf.c)
- **Type**: Non-preemptive (`preemptive = false`).
- **Selection Rule**: Scans the ready queue for the `PROC_READY` process with the smallest `burst_estimate`.
- **Tie-Breaking**: Deterministic — earlier `arrival_tick` first, then lower `pid`.
- **Preemption**: None (`should_preempt` always returns `false`). Once selected, a process runs until it terminates, blocks, or yields voluntarily.
- **Burst Assumption**: Uses the `burst_estimate` supplied at `process_create()`.
