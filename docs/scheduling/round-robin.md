# Round Robin (RR)

- **File**: [kernel/scheduler/algorithms/round_robin.c](file:///home/israfil/Desktop/cachyOS/kernel/scheduler/algorithms/round_robin.c)
- **Type**: Preemptive (`preemptive = true`).
- **Selection Rule**: Strict FIFO dequeue from the front of `ready_queue_t`.
- **Quantum Configuration**: Configured via `scheduler_set_quantum(ticks)` (default `SCHED_DEFAULT_QUANTUM = 5` ticks at 100 Hz = 50 ms).
- **Preemption**: `scheduler_on_tick()` decrements `current->quantum_remaining`; when it reaches `0` and another process is `READY`, `current` is moved to `PROC_READY` at the back of the queue and the next process is dispatched with a fresh quantum.
- **Starvation**: Bounded by `ready_queue_size() × quantum` ticks for finite CPU-bound workloads.
