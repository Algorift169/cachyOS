#ifndef KERNEL_SCHED_ALGOS_H
#define KERNEL_SCHED_ALGOS_H

#include "kernel/scheduler.h"

const sched_policy_t *sched_policy_sjf(void);
const sched_policy_t *sched_policy_srtf(void);
const sched_policy_t *sched_policy_rr(void);
const sched_policy_t *sched_policy_priority_np(void);
const sched_policy_t *sched_policy_priority_p(void);

#endif /* KERNEL_SCHED_ALGOS_H */
