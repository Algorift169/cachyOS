#include "kernel/sched_algos.h"

static pcb_t *sjf_select_next(ready_queue_t *rq)
{
    uint32_t count = ready_queue_size(rq);
    if (count == 0U)
    {
        return NULL;
    }

    pcb_t *best = ready_queue_get_at(rq, 0U);
    for (uint32_t i = 1U; i < count; i++)
    {
        pcb_t *cand = ready_queue_get_at(rq, i);
        if (cand->burst_estimate < best->burst_estimate)
        {
            best = cand;
        }
        else if (cand->burst_estimate == best->burst_estimate)
        {
            if (cand->arrival_tick < best->arrival_tick ||
                (cand->arrival_tick == best->arrival_tick && cand->pid < best->pid))
            {
                best = cand;
            }
        }
    }

    ready_queue_remove(rq, best);
    return best;
}

static bool sjf_should_preempt(const pcb_t *current, const pcb_t *candidate,
                               uint32_t quantum_remaining)
{
    (void)current;
    (void)candidate;
    (void)quantum_remaining;
    return false; /* Non-preemptive */
}

static const sched_policy_t sjf_policy = {
    .id = SCHED_POLICY_SJF,
    .name = "SJF (Non-Preemptive)",
    .preemptive = false,
    .select_next = sjf_select_next,
    .should_preempt = sjf_should_preempt,
};

const sched_policy_t *sched_policy_sjf(void)
{
    return &sjf_policy;
}
