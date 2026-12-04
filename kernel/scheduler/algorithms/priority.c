#include "kernel/sched_algos.h"

/*
 * Priority convention: numerically SMALLER value = HIGHER priority
 * (0 = highest, 7 = lowest). Ties are broken in FIFO ready-queue order.
 */
static pcb_t *priority_select_next(ready_queue_t *rq) {
    uint32_t count = ready_queue_size(rq);
    if (count == 0U) {
        return NULL;
    }

    pcb_t *best = ready_queue_get_at(rq, 0U);
    for (uint32_t i = 1U; i < count; i++) {
        pcb_t *cand = ready_queue_get_at(rq, i);
        if (cand->priority < best->priority) {
            best = cand;
        }
    }

    ready_queue_remove(rq, best);
    return best;
}

static bool priority_np_should_preempt(const pcb_t *current,
                                       const pcb_t *candidate,
                                       uint32_t quantum_remaining) {
    (void)current;
    (void)candidate;
    (void)quantum_remaining;
    return false;
}

static bool priority_p_should_preempt(const pcb_t *current,
                                      const pcb_t *candidate,
                                      uint32_t quantum_remaining) {
    (void)quantum_remaining;
    if (current == NULL || current->is_idle || candidate == NULL) {
        return false;
    }
    return candidate->priority < current->priority;
}

static const sched_policy_t priority_np_policy = {
    .id = SCHED_POLICY_PRIORITY_NP,
    .name = "Priority (Non-Preemptive)",
    .preemptive = false,
    .select_next = priority_select_next,
    .should_preempt = priority_np_should_preempt,
};

static const sched_policy_t priority_p_policy = {
    .id = SCHED_POLICY_PRIORITY_P,
    .name = "Priority (Preemptive)",
    .preemptive = true,
    .select_next = priority_select_next,
    .should_preempt = priority_p_should_preempt,
};

const sched_policy_t *sched_policy_priority_np(void) {
    return &priority_np_policy;
}

const sched_policy_t *sched_policy_priority_p(void) {
    return &priority_p_policy;
}
