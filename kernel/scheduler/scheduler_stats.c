#include "arch/x86/io.h"
#include "kernel/scheduler.h"
#include "lib/string.h"

static sched_stats_t g_stats;
static sched_gantt_entry_t g_gantt[SCHED_GANTT_MAX];
static uint32_t g_gantt_count = 0U;
static uint32_t g_gantt_head = 0U;
static bool g_has_active_slice = false;
static uint32_t g_active_gantt_idx = 0U;

static uint32_t udiv64_32_local(uint64_t n, uint32_t d)
{
    if (d == 0U)
    {
        return 0U;
    }
    uint64_t q = 0ULL;
    uint64_t r = 0ULL;
    for (int i = 63; i >= 0; i--)
    {
        r = (r << 1) | ((n >> i) & 1ULL);
        if (r >= d)
        {
            r -= d;
            q |= (1ULL << i);
        }
    }
    return (uint32_t)q;
}

void sched_stats_reset(void)
{
    uint32_t flags = cpu_irq_save();
    memset(&g_stats, 0, sizeof(g_stats));
    memset(g_gantt, 0, sizeof(g_gantt));
    g_gantt_count = 0U;
    g_gantt_head = 0U;
    g_has_active_slice = false;
    g_active_gantt_idx = 0U;
    cpu_irq_restore(flags);
}

void sched_stats_record_tick(bool is_idle)
{
    g_stats.total_ticks++;
    if (is_idle)
    {
        g_stats.idle_ticks++;
    }
    else
    {
        g_stats.busy_ticks++;
    }
    if (g_has_active_slice)
    {
        g_gantt[g_active_gantt_idx].end_tick++;
    }
}

void sched_stats_record_switch(uint32_t next_pid, const char *name, sched_policy_id_t policy,
                               uint64_t tick, bool is_preemption)
{
    g_stats.total_context_switches++;
    if (is_preemption)
    {
        g_stats.total_preemptions++;
    }

    if (g_has_active_slice)
    {
        g_gantt[g_active_gantt_idx].end_tick = tick;
    }

    uint32_t idx = g_gantt_head;
    g_gantt[idx].pid = next_pid;
    if (name != NULL)
    {
        strncpy(g_gantt[idx].name, name, PROCESS_NAME_MAX - 1U);
        g_gantt[idx].name[PROCESS_NAME_MAX - 1U] = '\0';
    }
    else
    {
        g_gantt[idx].name[0] = '\0';
    }
    g_gantt[idx].start_tick = tick;
    g_gantt[idx].end_tick = tick;
    g_gantt[idx].policy = policy;

    g_active_gantt_idx = idx;
    g_has_active_slice = true;
    g_gantt_head = (g_gantt_head + 1U) % SCHED_GANTT_MAX;
    if (g_gantt_count < SCHED_GANTT_MAX)
    {
        g_gantt_count++;
    }
}

void sched_stats_record_completion(const pcb_t *proc)
{
    if (proc == NULL)
    {
        return;
    }
    g_stats.completed_processes++;
    g_stats.sum_waiting_ticks += proc->waiting_ticks;
    g_stats.sum_turnaround_ticks += proc->turnaround_ticks;
    g_stats.sum_response_ticks += proc->response_ticks;
}

void scheduler_get_stats(sched_stats_t *out)
{
    if (out == NULL)
    {
        return;
    }
    uint32_t flags = cpu_irq_save();
    *out = g_stats;
    cpu_irq_restore(flags);
}

uint32_t scheduler_get_gantt(sched_gantt_entry_t *out, uint32_t max_entries)
{
    if (out == NULL || max_entries == 0U)
    {
        return 0U;
    }
    uint32_t flags = cpu_irq_save();
    uint32_t count = (g_gantt_count < max_entries) ? g_gantt_count : max_entries;
    uint32_t start = (g_gantt_head + SCHED_GANTT_MAX - count) % SCHED_GANTT_MAX;
    for (uint32_t i = 0; i < count; i++)
    {
        out[i] = g_gantt[(start + i) % SCHED_GANTT_MAX];
    }
    cpu_irq_restore(flags);
    return count;
}

uint32_t sched_stats_avg_waiting(const sched_stats_t *s)
{
    if (s == NULL || s->completed_processes == 0U)
    {
        return 0U;
    }
    return udiv64_32_local(s->sum_waiting_ticks, s->completed_processes);
}

uint32_t sched_stats_avg_turnaround(const sched_stats_t *s)
{
    if (s == NULL || s->completed_processes == 0U)
    {
        return 0U;
    }
    return udiv64_32_local(s->sum_turnaround_ticks, s->completed_processes);
}

uint32_t sched_stats_avg_response(const sched_stats_t *s)
{
    if (s == NULL || s->completed_processes == 0U)
    {
        return 0U;
    }
    return udiv64_32_local(s->sum_response_ticks, s->completed_processes);
}

uint32_t sched_stats_cpu_util_pct(const sched_stats_t *s)
{
    if (s == NULL || s->total_ticks == 0U)
    {
        return 0U;
    }
    return udiv64_32_local(s->busy_ticks * 100ULL, (uint32_t)s->total_ticks);
}
