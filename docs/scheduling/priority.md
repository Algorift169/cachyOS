# Priority Scheduling (Non-Preemptive & Preemptive)

- **File**: [kernel/scheduler/algorithms/priority.c](file:///home/israfil/Desktop/cachyOS/kernel/scheduler/algorithms/priority.c)
- **Priority Convention**: Numerically **smaller** value = **higher** priority (`0` = highest, `7` = lowest, default `2`).
- **Tie-Breaking**: FIFO order in the ready queue.
- **Modes**:
  - `SCHED_POLICY_PRIORITY_NP`: Non-preemptive; runs until completion, block, or yield.
  - `SCHED_POLICY_PRIORITY_P`: Preemptive; immediately preempts `current` on arrival or tick if `candidate->priority < current->priority`.
- **Starvation Prevention (Aging)**: Every `SCHED_AGING_THRESHOLD` (`20`) ticks a `READY` process waits in the ready queue, its effective `priority` is improved by 1 (down to `0`). Once scheduled, `priority` resets to `base_priority`.
