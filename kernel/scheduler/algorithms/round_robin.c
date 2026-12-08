#include "kernel/sched_algos.h"

static pcb_t *rr_select_next(ready_queue_t *rq)
{
    return ready_queue_dequeue(rq); /* Strict FIFO */
}

static bool rr_should_preempt(const pcb_t *current, const pcb_t *candidate,
                              uint32_t quantum_remaining)
{
    if (current == NULL || current->is_idle || candidate == NULL)
    {
        return false;
    }
    return quantum_remaining == 0U;
}

static const sched_policy_t rr_policy = {
    .id = SCHED_POLICY_RR,
    .name = "Round Robin",
    .preemptive = true,
    .select_next = rr_select_next,
    .should_preempt = rr_should_preempt,
};

const sched_policy_t *sched_policy_rr(void)
{
    return &rr_policy;
}
