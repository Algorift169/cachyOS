# Scheduler Architecture (`kernel/scheduler/`)

## Modular Separation

- **Process Management**: [kernel/process/pcb.c](file:///home/israfil/Desktop/cachyOS/kernel/process/pcb.c), [kernel/process/process.c](file:///home/israfil/Desktop/cachyOS/kernel/process/process.c)
- **Ready Queue**: [kernel/scheduler/ready_queue.c](file:///home/israfil/Desktop/cachyOS/kernel/scheduler/ready_queue.c) (algorithm-independent, `PROC_READY`-only, duplicate-free)
- **Scheduler Core**: [kernel/scheduler/scheduler.c](file:///home/israfil/Desktop/cachyOS/kernel/scheduler/scheduler.c)
- **Scheduling Policies**: `kernel/scheduler/algorithms/{sjf,srtf,round_robin,priority}.c`
- **Statistics & Gantt**: [kernel/scheduler/scheduler_stats.c](file:///home/israfil/Desktop/cachyOS/kernel/scheduler/scheduler_stats.c)
- **VGA Visualizer**: `kernel/scheduler/visualizer/` (reads scheduler state outside interrupt context)

## Idle Process

PID 2 (`idle`) executes `sti; hlt` in a loop and is scheduled only when the ready queue is empty and no other process is `RUNNING`. It is never placed in the ready queue.

## Policy Switching & Preemption

`scheduler_set_policy()` updates the active `sched_policy_t` pointer under `cpu_irq_save()` and resets the current process's `quantum_remaining` without disturbing the ready queue or active contexts. `g_in_scheduler` guards against nested re-entry.

## Known Limitations

- Single-CPU (uniprocessor) Ring 0 kernel threads sharing the kernel address space.
- `SJF`, `SRTF`, and `Priority` scheduling demonstrations rely on supplied `burst_estimate` metadata; a general-purpose OS cannot know exact future CPU bursts in advance.
