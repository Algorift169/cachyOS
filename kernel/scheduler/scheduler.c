#include "kernel/scheduler.h"
#include "arch/x86/context.h"
#include "arch/x86/io.h"
#include "drivers/timer.h"
#include "kernel/log.h"
#include "kernel/sched_algos.h"
#include <stddef.h>

static ready_queue_t g_rq;
static const sched_policy_t *g_policy = NULL;
static uint32_t g_quantum = SCHED_DEFAULT_QUANTUM;
static bool g_sched_enabled = false;
static volatile bool g_in_scheduler = false;
static volatile bool g_preempt_pending = false;
static pcb_t *g_idle_proc = NULL;
static pcb_t *g_monitor_proc = NULL;
static uint64_t g_monitor_wake_tick = 0ULL;

static void idle_task_entry(void *arg)
{
    (void)arg;
    for (;;)
    {
        cpu_sti();
        cpu_hlt();
    }
}

static void idle_trampoline(void)
{
    cpu_sti();
    idle_task_entry(NULL);
}

static const sched_policy_t *lookup_policy(sched_policy_id_t id)
{
    switch (id)
    {
    case SCHED_POLICY_SJF:
        return sched_policy_sjf();
    case SCHED_POLICY_SRTF:
        return sched_policy_srtf();
    case SCHED_POLICY_RR:
        return sched_policy_rr();
    case SCHED_POLICY_PRIORITY_NP:
        return sched_policy_priority_np();
    case SCHED_POLICY_PRIORITY_P:
        return sched_policy_priority_p();
    default:
        return NULL;
    }
}

bool scheduler_init(sched_policy_id_t initial_policy)
{
    ready_queue_init(&g_rq);
    sched_stats_reset();

    const sched_policy_t *pol = lookup_policy(initial_policy);
    if (pol == NULL)
    {
        pol = sched_policy_rr();
    }
    g_policy = pol;
    g_quantum = SCHED_DEFAULT_QUANTUM;
    g_sched_enabled = false;
    g_in_scheduler = false;

    g_idle_proc = pcb_alloc("idle", 1U, true);
    if (g_idle_proc == NULL)
    {
        klog_error("sched", "Failed to create idle process");
        return false;
    }
    g_idle_proc->is_idle = true;
    g_idle_proc->priority = PROCESS_PRIO_LOWEST;
    g_idle_proc->base_priority = PROCESS_PRIO_LOWEST;
    pcb_init_context(g_idle_proc, idle_task_entry, NULL, idle_trampoline);
    (void)pcb_set_state(g_idle_proc, PROC_READY);

    pcb_t *cur = process_get_current();
    if (cur != NULL)
    {
        cur->quantum_remaining = g_quantum;
    }

    timer_register_callback(scheduler_on_tick);
    klog_ok("sched", "Scheduler initialized (policy='%s', quantum=%u ticks)", g_policy->name,
            g_quantum);
    return true;
}

void scheduler_enable(bool enabled)
{
    uint32_t flags = cpu_irq_save();
    g_sched_enabled = enabled;
    cpu_irq_restore(flags);
}

bool scheduler_is_enabled(void)
{
    return g_sched_enabled;
}

bool scheduler_set_policy(sched_policy_id_t policy_id)
{
    const sched_policy_t *pol = lookup_policy(policy_id);
    if (pol == NULL)
    {
        return false;
    }
    uint32_t flags = cpu_irq_save();
    g_policy = pol;
    pcb_t *cur = process_get_current();
    if (cur != NULL)
    {
        cur->quantum_remaining = g_quantum;
    }
    cpu_irq_restore(flags);
    return true;
}

sched_policy_id_t scheduler_get_policy_id(void)
{
    return (g_policy != NULL) ? g_policy->id : SCHED_POLICY_RR;
}

const char *scheduler_get_policy_name(void)
{
    return (g_policy != NULL) ? g_policy->name : "None";
}

void scheduler_set_quantum(uint32_t quantum_ticks)
{
    if (quantum_ticks == 0U)
    {
        quantum_ticks = 1U;
    }
    uint32_t flags = cpu_irq_save();
    g_quantum = quantum_ticks;
    cpu_irq_restore(flags);
}

uint32_t scheduler_get_quantum(void)
{
    return g_quantum;
}

static void dispatch_switch(pcb_t *next, bool is_preemption)
{
    pcb_t *prev = process_get_current();
    if (next == NULL || next == prev)
    {
        return;
    }

    g_in_scheduler = true;

    if (prev != NULL && prev->state == PROC_RUNNING)
    {
        (void)pcb_set_state(prev, PROC_READY);
        if (!prev->is_idle)
        {
            (void)ready_queue_enqueue(&g_rq, prev);
        }
    }

    (void)pcb_set_state(next, PROC_RUNNING);
    next->quantum_remaining = g_quantum;
    next->age_ticks = 0U;
    next->priority = next->base_priority;
    next->context_switches++;

    uint64_t now = timer_get_ticks();
    next->last_scheduled_tick = now;
    if (!next->has_started)
    {
        next->has_started = true;
        next->first_start_tick = now;
        next->response_ticks = (uint32_t)(now - next->arrival_tick);
    }

    sched_stats_record_switch(next->pid, next->name, g_policy->id, now, is_preemption);
    process_set_current(next);
    g_in_scheduler = false;

    ctx_switch(prev ? &prev->context : NULL, &next->context);
}

void scheduler_schedule(void)
{
    if (g_policy == NULL || g_in_scheduler)
    {
        return;
    }

    uint32_t flags = cpu_irq_save();
    pcb_t *cur = process_get_current();
    pcb_t *next = g_policy->select_next(&g_rq);

    if (next == NULL)
    {
        if (cur != NULL && cur->state == PROC_RUNNING)
        {
            cpu_irq_restore(flags);
            return;
        }
        next = g_idle_proc;
    }

    dispatch_switch(next, false);
    cpu_irq_restore(flags);
}

void scheduler_yield(void)
{
    if (g_policy == NULL || g_in_scheduler)
    {
        return;
    }

    uint32_t flags = cpu_irq_save();
    pcb_t *cur = process_get_current();
    pcb_t *next = g_policy->select_next(&g_rq);

    if (next == NULL)
    {
        if (cur != NULL && cur->state == PROC_RUNNING)
        {
            cpu_irq_restore(flags);
            return;
        }
        next = g_idle_proc;
    }

    dispatch_switch(next, false);
    cpu_irq_restore(flags);
}

bool scheduler_add_process(pcb_t *proc)
{
    if (proc == NULL || proc->state != PROC_READY)
    {
        return false;
    }

    uint32_t flags = cpu_irq_save();
    if (!ready_queue_enqueue(&g_rq, proc))
    {
        cpu_irq_restore(flags);
        return false;
    }

    pcb_t *cur = process_get_current();
    if (g_sched_enabled && !g_in_scheduler && g_policy != NULL && cur != NULL)
    {
        if (cur->is_idle ||
            (g_policy->preemptive && g_policy->should_preempt(cur, proc, cur->quantum_remaining)))
        {
            pcb_t *next = g_policy->select_next(&g_rq);
            if (next != NULL && next != cur)
            {
                dispatch_switch(next, !cur->is_idle);
            }
        }
    }

    cpu_irq_restore(flags);
    return true;
}

void scheduler_remove_process(pcb_t *proc)
{
    uint32_t flags = cpu_irq_save();
    (void)ready_queue_remove(&g_rq, proc);
    cpu_irq_restore(flags);
}

void scheduler_preemption_point(void)
{
    if (!g_sched_enabled || g_in_scheduler || g_policy == NULL || !g_preempt_pending)
    {
        return;
    }

    uint32_t flags = cpu_irq_save();
    g_preempt_pending = false;
    pcb_t *cur = process_get_current();
    uint32_t rq_count = ready_queue_size(&g_rq);
    pcb_t *next = NULL;

    if (cur != NULL && cur->is_idle)
    {
        next = g_policy->select_next(&g_rq);
    }
    else
    {
        for (uint32_t i = 0; i < rq_count; i++)
        {
            pcb_t *candidate = ready_queue_get_at(&g_rq, i);
            if (candidate != NULL &&
                g_policy->should_preempt(cur, candidate, cur->quantum_remaining))
            {
                next = candidate;
                break;
            }
        }
        if (next == NULL && cur != NULL && cur->quantum_remaining == 0U)
        {
            next = g_policy->select_next(&g_rq);
        }
    }

    if (next != NULL && next != cur)
    {
        dispatch_switch(next, !cur->is_idle);
    }
    cpu_irq_restore(flags);
}

void scheduler_on_tick(uint64_t ticks)
{
    (void)ticks;
    if (!g_sched_enabled || g_in_scheduler || g_policy == NULL)
    {
        return;
    }

    pcb_t *cur = process_get_current();
    if (cur == NULL)
    {
        return;
    }

    sched_stats_record_tick(cur->is_idle);

    if (!cur->is_idle)
    {
        cur->executed_ticks++;
        if (cur->remaining_burst > 0U)
        {
            cur->remaining_burst--;
        }
        if (cur->quantum_remaining > 0U)
        {
            cur->quantum_remaining--;
        }
    }

    /* Aging to prevent starvation of READY processes */
    uint32_t rq_count = ready_queue_size(&g_rq);
    for (uint32_t i = 0; i < rq_count; i++)
    {
        pcb_t *p = ready_queue_get_at(&g_rq, i);
        if (p != NULL)
        {
            p->age_ticks++;
            if (p->age_ticks >= SCHED_AGING_THRESHOLD)
            {
                p->age_ticks = 0U;
                if (p->priority > PROCESS_PRIO_HIGHEST)
                {
                    p->priority--;
                }
            }
        }
    }

    if (g_monitor_proc != NULL && ticks >= g_monitor_wake_tick)
    {
        pcb_t *mon = g_monitor_proc;
        if (mon != cur && mon->state == PROC_READY && ready_queue_remove(&g_rq, mon))
        {
            dispatch_switch(mon, false);
            return;
        }
    }

    if (rq_count == 0U)
    {
        return;
    }

    bool need_preempt = false;
    if (cur->is_idle)
    {
        need_preempt = true;
    }
    else if (g_policy->preemptive)
    {
        for (uint32_t i = 0; i < rq_count; i++)
        {
            pcb_t *cand = ready_queue_get_at(&g_rq, i);
            if (g_policy->should_preempt(cur, cand, cur->quantum_remaining))
            {
                need_preempt = true;
                break;
            }
        }
    }

    if (need_preempt)
    {
        g_preempt_pending = true;
    }
}

void scheduler_on_process_terminated(const pcb_t *proc)
{
    sched_stats_record_completion(proc);
}

const ready_queue_t *scheduler_get_ready_queue(void)
{
    return &g_rq;
}

pcb_t *scheduler_get_idle_process(void)
{
    return g_idle_proc;
}

void scheduler_set_monitor_wakeup(pcb_t *proc, uint64_t wake_tick)
{
    uint32_t flags = cpu_irq_save();
    g_monitor_proc = proc;
    g_monitor_wake_tick = wake_tick;
    cpu_irq_restore(flags);
}

void scheduler_clear_monitor_wakeup(void)
{
    uint32_t flags = cpu_irq_save();
    g_monitor_proc = NULL;
    g_monitor_wake_tick = 0ULL;
    cpu_irq_restore(flags);
}
