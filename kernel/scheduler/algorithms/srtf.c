#include "kernel/sched_algos.h"

static pcb_t *srtf_select_next(ready_queue_t *rq)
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
        if (cand->remaining_burst < best->remaining_burst)
        {
            best = cand;
        }
        else if (cand->remaining_burst == best->remaining_burst)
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

static bool srtf_should_preempt(const pcb_t *current, const pcb_t *candidate,
                                uint32_t quantum_remaining)
{
    (void)quantum_remaining;
    if (current == NULL || current->is_idle || candidate == NULL)
    {
        return false;
    }
    return candidate->remaining_burst < current->remaining_burst;
}

static const sched_policy_t srtf_policy = {
    .id = SCHED_POLICY_SRTF,
    .name = "SRTF (Preemptive)",
    .preemptive = true,
    .select_next = srtf_select_next,
    .should_preempt = srtf_should_preempt,
};

const sched_policy_t *sched_policy_srtf(void)
{
    return &srtf_policy;
}
