# Scheduling Metrics (`kernel/scheduler/scheduler_stats.c`)

## Resolution

All metrics are measured in PIT timer ticks (`100 Hz` default = `10 ms` per tick).

## Per-Process Metrics (`pcb_t`)

- **Arrival Time**: `arrival_tick` (tick at process creation).
- **First Response / Response Time**: `response_ticks = first_start_tick - arrival_tick`.
- **Execution Time**: `executed_ticks` (ticks spent `PROC_RUNNING`).
- **Turnaround Time**: `turnaround_ticks = termination_tick - arrival_tick`.
- **Waiting Time**: `waiting_ticks = turnaround_ticks - executed_ticks` (time spent not running between arrival and termination).
- **Context Switches**: `context_switches` (number of times dispatched onto the CPU).

## Global Scheduler Metrics (`sched_stats_t`)

- `total_ticks`, `busy_ticks`, `idle_ticks`, `cpu_util_pct = (busy_ticks * 100) / total_ticks`.
- `total_context_switches`, `total_preemptions`, `completed_processes`.
- `avg_waiting`, `avg_turnaround`, `avg_response` across completed processes.
- **Gantt Timeline**: Last `64` actual context-switch slices (`pid`, `name`, `start_tick`, `end_tick`, `policy`) recorded in real time by `sched_stats_record_switch()`.
