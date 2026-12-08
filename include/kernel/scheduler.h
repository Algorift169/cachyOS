#ifndef KERNEL_SCHEDULER_H
#define KERNEL_SCHEDULER_H

#include "kernel/process.h"
#include "kernel/ready_queue.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SCHED_DEFAULT_QUANTUM 5U
#define SCHED_GANTT_MAX       64U
#define SCHED_AGING_THRESHOLD 20U

typedef enum {
    SCHED_POLICY_SJF = 0,
    SCHED_POLICY_SRTF = 1,
    SCHED_POLICY_RR = 2,
    SCHED_POLICY_PRIORITY_NP = 3,
    SCHED_POLICY_PRIORITY_P = 4,
} sched_policy_id_t;

typedef struct {
    sched_policy_id_t id;
    const char *name;
    bool preemptive;
    pcb_t *(*select_next)(ready_queue_t *rq);
    bool (*should_preempt)(const pcb_t *current, const pcb_t *candidate,
                           uint32_t quantum_remaining);
} sched_policy_t;

typedef struct {
    uint32_t pid;
    char name[PROCESS_NAME_MAX];
    uint64_t start_tick;
    uint64_t end_tick;
    sched_policy_id_t policy;
} sched_gantt_entry_t;

typedef struct {
    uint64_t total_ticks;
    uint64_t idle_ticks;
    uint64_t busy_ticks;
    uint32_t total_context_switches;
    uint32_t total_preemptions;
    uint32_t completed_processes;
    uint64_t sum_waiting_ticks;
    uint64_t sum_turnaround_ticks;
    uint64_t sum_response_ticks;
} sched_stats_t;

/* Core scheduler API */
bool scheduler_init(sched_policy_id_t initial_policy);
void scheduler_enable(bool enabled);
bool scheduler_is_enabled(void);

bool scheduler_set_policy(sched_policy_id_t policy_id);
sched_policy_id_t scheduler_get_policy_id(void);
const char *scheduler_get_policy_name(void);

void scheduler_set_quantum(uint32_t quantum_ticks);
uint32_t scheduler_get_quantum(void);

bool scheduler_add_process(pcb_t *proc);
void scheduler_remove_process(pcb_t *proc);
void scheduler_schedule(void);
void scheduler_yield(void);
void scheduler_on_tick(uint64_t ticks);
void scheduler_preemption_point(void);
void scheduler_on_process_terminated(const pcb_t *proc);

const ready_queue_t *scheduler_get_ready_queue(void);
pcb_t *scheduler_get_idle_process(void);
void scheduler_set_monitor_wakeup(pcb_t *proc, uint64_t wake_tick);
void scheduler_clear_monitor_wakeup(void);

/* Statistics & Gantt timeline (kernel/scheduler/scheduler_stats.c) */
void sched_stats_reset(void);
void sched_stats_record_tick(bool is_idle);
void sched_stats_record_switch(uint32_t next_pid, const char *name,
                               sched_policy_id_t policy, uint64_t tick,
                               bool is_preemption);
void sched_stats_record_completion(const pcb_t *proc);
void scheduler_get_stats(sched_stats_t *out);
uint32_t scheduler_get_gantt(sched_gantt_entry_t *out, uint32_t max_entries);

uint32_t sched_stats_avg_waiting(const sched_stats_t *s);
uint32_t sched_stats_avg_turnaround(const sched_stats_t *s);
uint32_t sched_stats_avg_response(const sched_stats_t *s);
uint32_t sched_stats_cpu_util_pct(const sched_stats_t *s);

#endif /* KERNEL_SCHEDULER_H */
