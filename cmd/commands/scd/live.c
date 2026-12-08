#include "arch/x86/io.h"
#include "cmd/commands/scd/scd.h"
#include "cmd/signal.h"
#include "console/console.h"
#include "drivers/keyboard.h"
#include "drivers/timer.h"
#include "fs/vfs.h"
#include "kernel/process.h"
#include "kernel/scheduler.h"
#include "lib/string.h"

static sched_policy_id_t map_algo_to_policy(scd_algo_t algo)
{
    switch (algo)
    {
    case SCD_ALGO_SJF:
        return SCHED_POLICY_SJF;
    case SCD_ALGO_SRTF:
        return SCHED_POLICY_SRTF;
    case SCD_ALGO_RR:
        return SCHED_POLICY_RR;
    case SCD_ALGO_PRIORITY:
        return SCHED_POLICY_PRIORITY_NP;
    case SCD_ALGO_PRIORITY_P:
    case SCD_ALGO_AGING:
        return SCHED_POLICY_PRIORITY_P;
    case SCD_ALGO_FCFS:
    default:
        return SCHED_POLICY_PRIORITY_NP;
    }
}

bool scd_run_live(const scd_request_t *req, uint32_t max_monitor_ticks)
{
    if (req == NULL || req->count == 0U)
    {
        return false;
    }

    if (vfs_get_uid() != 0U)
    {
        console_write("scd live: CUDO root authorization required\n");
        return false;
    }

    /* Validate all PIDs against actual process manager */
    for (uint32_t i = 0; i < req->count; i++)
    {
        pcb_t *p = process_get_by_pid(req->pids[i]);
        if (p == NULL || p->state == PROC_TERMINATED)
        {
            console_printf("scd live: PID %u not found or terminated\n", req->pids[i]);
            return false;
        }
    }

    /* Save original scheduler policy and any modified priorities */
    sched_policy_id_t orig_policy = scheduler_get_policy_id();
    sched_policy_id_t new_policy = map_algo_to_policy(req->algo);
    uint32_t orig_prio[SCD_MAX_PROCS];
    uint32_t orig_base_prio[SCD_MAX_PROCS];
    bool saved_prio[SCD_MAX_PROCS];
    memset(orig_prio, 0, sizeof(orig_prio));
    memset(orig_base_prio, 0, sizeof(orig_base_prio));
    memset(saved_prio, 0, sizeof(saved_prio));

    uint32_t flags = cpu_irq_save();
    bool set_ok = scheduler_set_policy(new_policy);
    if (set_ok && req->algo == SCD_ALGO_RR)
    {
        scheduler_set_quantum(req->quantum);
    }
    if (set_ok && req->has_priority)
    {
        for (uint32_t i = 0; i < req->count; i++)
        {
            pcb_t *p = process_get_by_pid(req->pids[i]);
            if (p != NULL)
            {
                orig_prio[i] = p->priority;
                orig_base_prio[i] = p->base_priority;
                saved_prio[i] = true;
                p->priority = req->procs[i].priority;
                p->base_priority = req->procs[i].priority;
            }
        }
    }
    cpu_irq_restore(flags);

    if (!set_ok)
    {
        console_write("scd live: failed to switch kernel scheduler policy\n");
        return false;
    }

    console_printf("scd live: policy='%s' (global). Monitoring %u PID(s)...\n",
                   scheduler_get_policy_name(), req->count);

    uint64_t start_tick = timer_get_ticks();
    uint32_t limit = (max_monitor_ticks > 0U) ? max_monitor_ticks : 50U;
    bool interrupted = false;

    scheduler_set_monitor_wakeup(process_get_current(), start_tick + limit);

    while ((timer_get_ticks() - start_tick) < limit)
    {
        if (shell_signal_interrupted())
        {
            interrupted = true;
            break;
        }
        if (keyboard_has_char())
        {
            char c = keyboard_getchar();
            if (c == 0x03)
            { /* Ctrl+C */
                interrupted = true;
                break;
            }
        }
        bool all_done = true;
        for (uint32_t i = 0; i < req->count; i++)
        {
            pcb_t *p = process_get_by_pid(req->pids[i]);
            if (p != NULL && p->state != PROC_TERMINATED)
            {
                all_done = false;
                break;
            }
        }
        if (all_done)
        {
            break;
        }
        process_yield();
        cpu_hlt();
    }

    scheduler_clear_monitor_wakeup();

    /* Collect real kernel statistics */
    uint64_t end_tick = timer_get_ticks();
    scd_sim_proc_t results[SCD_MAX_PROCS];
    memset(results, 0, sizeof(results));
    for (uint32_t i = 0; i < req->count; i++)
    {
        pcb_t *p = process_get_by_pid(req->pids[i]);
        results[i].id = req->pids[i];
        if (p != NULL)
        {
            strncpy(results[i].name, p->name, sizeof(results[i].name) - 1U);
            results[i].at = (uint32_t)p->arrival_tick;
            results[i].bt = p->executed_ticks;
            results[i].started = p->has_started;
            results[i].rt = p->response_ticks;
            if (p->state == PROC_TERMINATED)
            {
                results[i].completed = true;
                results[i].ct = (uint32_t)p->termination_tick;
                results[i].tat = p->turnaround_ticks;
                results[i].wt = p->waiting_ticks;
            }
            else if (p->has_started && end_tick >= p->arrival_tick)
            {
                uint32_t tat = (uint32_t)(end_tick - p->arrival_tick);
                results[i].tat = tat;
                results[i].wt = (tat >= results[i].bt) ? (tat - results[i].bt) : 0U;
            }
        }
    }

    /* Collect Gantt chart slices recorded during the live window */
    sched_gantt_entry_t raw_gantt[SCHED_GANTT_MAX];
    uint32_t raw_count = scheduler_get_gantt(raw_gantt, SCHED_GANTT_MAX);
    scd_gantt_slice_t gantt[SCD_MAX_GANTT];
    uint32_t gantt_count = 0U;
    for (uint32_t i = 0; i < raw_count && gantt_count < SCD_MAX_GANTT; i++)
    {
        if (raw_gantt[i].end_tick <= start_tick || raw_gantt[i].end_tick <= raw_gantt[i].start_tick)
        {
            continue;
        }
        scd_gantt_slice_t *s = &gantt[gantt_count++];
        bool is_idle = (strcmp(raw_gantt[i].name, "idle") == 0);
        s->is_idle = is_idle;
        strncpy(s->name, is_idle ? "IDLE" : raw_gantt[i].name, sizeof(s->name) - 1U);
        s->name[sizeof(s->name) - 1U] = '\0';
        s->start = (uint32_t)raw_gantt[i].start_tick;
        s->end = (uint32_t)raw_gantt[i].end_tick;
    }

    /* Restore original scheduler policy and priorities safely */
    flags = cpu_irq_save();
    if (req->has_priority)
    {
        for (uint32_t i = 0; i < req->count; i++)
        {
            if (saved_prio[i])
            {
                pcb_t *p = process_get_by_pid(req->pids[i]);
                if (p != NULL)
                {
                    p->priority = orig_prio[i];
                    p->base_priority = orig_base_prio[i];
                }
            }
        }
    }
    (void)scheduler_set_policy(orig_policy);
    scheduler_set_quantum(SCHED_DEFAULT_QUANTUM);
    cpu_irq_restore(flags);

    if (interrupted)
    {
        console_write("scd live: interrupted (partial results)\n");
    }

    scd_print_results("LIVE", scd_algo_name(req->algo), req->quantum, req->algo == SCD_ALGO_RR,
                      results, req->count, gantt, gantt_count);
    return true;
}
