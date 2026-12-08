#include "arch/x86/io.h"
#include "drivers/timer.h"
#include "kernel/log.h"
#include "kernel/panic.h"
#include "kernel/process.h"
#include "kernel/ready_queue.h"
#include "kernel/scheduler.h"
#include "kernel/tests.h"
#include "kernel/visualizer.h"
#include "lib/string.h"

static volatile uint32_t coop_log[4];
static volatile uint32_t coop_idx = 0U;

static void coop_worker_a(void *arg)
{
    (void)arg;
    coop_log[coop_idx++] = 11U;
    process_yield();
    coop_log[coop_idx++] = 12U;
}

static void coop_worker_b(void *arg)
{
    (void)arg;
    coop_log[coop_idx++] = 21U;
    process_yield();
    coop_log[coop_idx++] = 22U;
}

typedef struct
{
    volatile uint32_t *counter;
    uint32_t target_ticks;
    volatile uint32_t *finish_order;
    volatile uint32_t *finish_idx;
    uint32_t id;
} busy_worker_arg_t;

static void busy_worker_entry(void *raw_arg)
{
    busy_worker_arg_t *w = (busy_worker_arg_t *)raw_arg;
    pcb_t *self = process_get_current();

    /* Run until executed_ticks reaches target_ticks (no voluntary yield!) */
    while (self->executed_ticks < w->target_ticks)
    {
        if (w->counter != NULL)
        {
            (*w->counter)++;
        }
        cpu_hlt();
    }

    if (w->finish_order != NULL && w->finish_idx != NULL)
    {
        uint32_t flags = cpu_irq_save();
        uint32_t pos = (*w->finish_idx)++;
        w->finish_order[pos] = w->id;
        cpu_irq_restore(flags);
    }
}

static void wait_for_pids_done(const int32_t *pids, uint32_t count)
{
    for (;;)
    {
        bool any_alive = false;
        for (uint32_t i = 0; i < count; i++)
        {
            pcb_t *p = process_get_by_pid((uint32_t)pids[i]);
            if (p != NULL && p->state != PROC_TERMINATED)
            {
                any_alive = true;
                break;
            }
        }
        if (!any_alive)
        {
            break;
        }
        process_yield();
        cpu_hlt();
    }
}

static void test_pcb_and_ready_queue(void)
{
    /* 1. PCB state transition validation */
    pcb_t *dummy = pcb_alloc("dummy_pcb", 1U, true);
    KASSERT(dummy != NULL);
    KASSERT(dummy->pid > 2U);
    KASSERT(dummy->state == PROC_NEW);
    KASSERT(dummy->kernel_stack_base != NULL);
    KASSERT((dummy->kernel_stack_top & 0x0FU) == 0U);

    /* Invalid transition: NEW -> RUNNING */
    KASSERT(!pcb_set_state(dummy, PROC_RUNNING));
    /* Valid: NEW -> READY */
    KASSERT(pcb_set_state(dummy, PROC_READY));

    /* 2. Ready queue ops */
    ready_queue_t rq;
    ready_queue_init(&rq);
    KASSERT(ready_queue_is_empty(&rq));
    KASSERT(ready_queue_enqueue(&rq, dummy));
    KASSERT(ready_queue_size(&rq) == 1U);
    KASSERT(ready_queue_contains(&rq, dummy));
    /* Duplicate insertion rejected */
    KASSERT(!ready_queue_enqueue(&rq, dummy));
    KASSERT(ready_queue_dequeue(&rq) == dummy);
    KASSERT(ready_queue_is_empty(&rq));

    KASSERT(pcb_set_state(dummy, PROC_TERMINATED));
    /* Invalid: TERMINATED -> READY */
    KASSERT(!pcb_set_state(dummy, PROC_READY));
    pcb_free(dummy);
    klog_ok("test", "PCB lifecycle, PID uniqueness, stack align & ready queue passed");
}

static void test_cooperative_ctx_switch(void)
{
    scheduler_enable(false);
    KASSERT(scheduler_set_policy(SCHED_POLICY_RR));

    coop_idx = 0U;
    memset((void *)coop_log, 0, sizeof(coop_log));

    int32_t pa = process_create("coop_a", coop_worker_a, NULL, 2U, 2U);
    int32_t pb = process_create("coop_b", coop_worker_b, NULL, 2U, 2U);
    KASSERT(pa > 0 && pb > 0 && pa != pb);

    scheduler_enable(true);
    wait_for_pids_done((const int32_t[]){pa, pb}, 2U);
    process_reap_terminated();

    /* Both processes must have executed stage 1, yielded, and resumed stage 2 */
    KASSERT(coop_idx == 4U);
    KASSERT(coop_log[0] == 11U && coop_log[1] == 21U && coop_log[2] == 12U && coop_log[3] == 22U);
    klog_ok("test", "x86 ctx_switch + cooperative yield/resume passed");
}

static void test_rr_preemption(void)
{
    scheduler_enable(false);
    sched_stats_reset();
    KASSERT(scheduler_set_policy(SCHED_POLICY_RR));
    scheduler_set_quantum(2U);

    volatile uint32_t c1 = 0U, c2 = 0U;
    volatile uint32_t order[2] = {0, 0};
    volatile uint32_t fidx = 0U;
    busy_worker_arg_t a1 = {&c1, 6U, order, &fidx, 1U};
    busy_worker_arg_t a2 = {&c2, 6U, order, &fidx, 2U};

    int32_t p1 = process_create("rr_1", busy_worker_entry, &a1, 2U, 6U);
    int32_t p2 = process_create("rr_2", busy_worker_entry, &a2, 2U, 6U);
    KASSERT(p1 > 0 && p2 > 0);

    scheduler_enable(true);
    wait_for_pids_done((const int32_t[]){p1, p2}, 2U);
    process_reap_terminated();

    sched_stats_t st;
    scheduler_get_stats(&st);
    KASSERT(c1 > 0U && c2 > 0U);
    KASSERT(st.total_preemptions > 0U);
    KASSERT(st.completed_processes == 2U);
    klog_ok("test", "Round Robin preemption passed (quantum=2, preempts=%u, csw=%u)",
            st.total_preemptions, st.total_context_switches);
}

static void test_sjf_and_priority_np(void)
{
    /* Test SJF: worker_D(3) -> worker_B(4) -> worker_C(6) -> worker_A(8) */
    scheduler_enable(false);
    sched_stats_reset();
    KASSERT(scheduler_set_policy(SCHED_POLICY_SJF));

    volatile uint32_t order[4] = {0, 0, 0, 0};
    volatile uint32_t fidx = 0U;
    busy_worker_arg_t wa = {NULL, 4U, order, &fidx, 1U}; /* burst est 8 */
    busy_worker_arg_t wb = {NULL, 2U, order, &fidx, 2U}; /* burst est 4 */
    busy_worker_arg_t wc = {NULL, 3U, order, &fidx, 3U}; /* burst est 6 */
    busy_worker_arg_t wd = {NULL, 2U, order, &fidx, 4U}; /* burst est 3 */

    int32_t pa = process_create("worker_A", busy_worker_entry, &wa, 2U, 8U);
    int32_t pb = process_create("worker_B", busy_worker_entry, &wb, 1U, 4U);
    int32_t pc = process_create("worker_C", busy_worker_entry, &wc, 3U, 6U);
    int32_t pd = process_create("worker_D", busy_worker_entry, &wd, 2U, 3U);
    KASSERT(pa > 0 && pb > 0 && pc > 0 && pd > 0);

    scheduler_enable(true);
    wait_for_pids_done((const int32_t[]){pa, pb, pc, pd}, 4U);

    sched_stats_t st;
    scheduler_get_stats(&st);
    KASSERT(order[0] == 4U && order[1] == 2U && order[2] == 3U && order[3] == 1U);
    KASSERT(sched_stats_avg_turnaround(&st) >= sched_stats_avg_waiting(&st));
    klog_ok("test",
            "SJF non-preemptive order (D->B->C->A) & metrics passed (avg_wait=%u, avg_turn=%u)",
            sched_stats_avg_waiting(&st), sched_stats_avg_turnaround(&st));
    process_reap_terminated();

    /* Test Priority Non-Preemptive: B(prio 1) -> A(prio 2) -> D(prio 2) -> C(prio 3) */
    scheduler_enable(false);
    sched_stats_reset();
    KASSERT(scheduler_set_policy(SCHED_POLICY_PRIORITY_NP));
    fidx = 0U;
    memset((void *)order, 0, sizeof(order));
    wa.target_ticks = 2U;
    wb.target_ticks = 2U;
    wc.target_ticks = 2U;
    wd.target_ticks = 2U;

    pa = process_create("worker_A", busy_worker_entry, &wa, 2U, 8U);
    pb = process_create("worker_B", busy_worker_entry, &wb, 1U, 4U);
    pc = process_create("worker_C", busy_worker_entry, &wc, 3U, 6U);
    pd = process_create("worker_D", busy_worker_entry, &wd, 2U, 3U);

    scheduler_enable(true);
    wait_for_pids_done((const int32_t[]){pa, pb, pc, pd}, 4U);
    KASSERT(order[0] == 2U && order[1] == 1U && order[2] == 4U && order[3] == 3U);
    process_reap_terminated();
    klog_ok("test", "Priority Non-Preemptive order (B->A->D->C) passed");
}

static void test_srtf_and_priority_preemptive(void)
{
    /* SRTF: start long(12), then spawn short(2) -> short finishes first */
    scheduler_enable(false);
    sched_stats_reset();
    KASSERT(scheduler_set_policy(SCHED_POLICY_SRTF));

    volatile uint32_t order[2] = {0, 0};
    volatile uint32_t fidx = 0U;
    busy_worker_arg_t wlong = {NULL, 6U, order, &fidx, 1U};
    busy_worker_arg_t wshort = {NULL, 2U, order, &fidx, 2U};

    int32_t pl = process_create("srtf_long", busy_worker_entry, &wlong, 2U, 12U);
    scheduler_enable(true);
    timer_sleep_ms(10);
    int32_t ps = process_create("srtf_short", busy_worker_entry, &wshort, 2U, 2U);
    KASSERT(pl > 0 && ps > 0);
    wait_for_pids_done((const int32_t[]){pl, ps}, 2U);
    KASSERT(order[0] == 2U && order[1] == 1U);
    process_reap_terminated();
    klog_ok("test", "SRTF preemption (short preempts long) passed");

    /* Priority Preemptive: start low(prio 5), then spawn high(prio 0) */
    scheduler_enable(false);
    sched_stats_reset();
    KASSERT(scheduler_set_policy(SCHED_POLICY_PRIORITY_P));
    fidx = 0U;
    order[0] = 0U;
    order[1] = 0U;
    busy_worker_arg_t wlow = {NULL, 5U, order, &fidx, 1U};
    busy_worker_arg_t whigh = {NULL, 2U, order, &fidx, 2U};

    int32_t plow = process_create("prio_low", busy_worker_entry, &wlow, 5U, 5U);
    scheduler_enable(true);
    timer_sleep_ms(10);
    int32_t phigh = process_create("prio_high", busy_worker_entry, &whigh, 0U, 2U);
    KASSERT(plow > 0 && phigh > 0);
    wait_for_pids_done((const int32_t[]){plow, phigh}, 2U);
    KASSERT(order[0] == 2U && order[1] == 1U);
    process_reap_terminated();
    klog_ok("test", "Priority Preemptive (high preempts low) passed");
}

static void test_aging_starvation_prevention(void)
{
    scheduler_enable(false);
    KASSERT(scheduler_set_policy(SCHED_POLICY_PRIORITY_NP));

    pcb_t *starved = pcb_alloc("starved_p", 1U, true);
    KASSERT(starved != NULL);
    starved->priority = 6U;
    starved->base_priority = 6U;
    KASSERT(pcb_set_state(starved, PROC_READY));
    KASSERT(scheduler_add_process(starved));

    /* Simulate 25 timer ticks while starved_p remains in READY queue */
    scheduler_enable(true);
    for (uint32_t t = 0; t < SCHED_AGING_THRESHOLD + 2U; t++)
    {
        scheduler_on_tick(timer_get_ticks());
    }
    scheduler_enable(false);
    KASSERT(starved->priority < starved->base_priority);
    scheduler_remove_process(starved);
    (void)pcb_set_state(starved, PROC_TERMINATED);
    pcb_free(starved);
    klog_ok("test", "Priority aging (starvation prevention) passed");
}

bool test_scheduler_and_multitasking(void)
{
    test_pcb_and_ready_queue();
    test_cooperative_ctx_switch();
    test_rr_preemption();
    test_sjf_and_priority_np();
    test_srtf_and_priority_preemptive();
    test_aging_starvation_prevention();

    /* Restore default RR policy and render VGA scheduler dashboard */
    KASSERT(scheduler_set_policy(SCHED_POLICY_RR));
    scheduler_set_quantum(SCHED_DEFAULT_QUANTUM);
    scheduler_enable(true);
    visualizer_render_dashboard();
    klog_ok("test", "VGA scheduler dashboard rendered");

    return true;
}
