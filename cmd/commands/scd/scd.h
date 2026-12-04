#ifndef CMD_SCD_H
#define CMD_SCD_H

#include "kernel/scheduler.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SCD_MAX_PROCS 16U
#define SCD_MAX_GANTT 64U
#define SCD_AGING_INTERVAL 5U

typedef enum {
    SCD_MODE_NONE = 0,
    SCD_MODE_HELP,
    SCD_MODE_LIST,
    SCD_MODE_STATUS,
    SCD_MODE_LIVE,
    SCD_MODE_SIM,
} scd_mode_t;

typedef enum {
    SCD_ALGO_FCFS = 0,
    SCD_ALGO_SJF,
    SCD_ALGO_SRTF,
    SCD_ALGO_RR,
    SCD_ALGO_PRIORITY,
    SCD_ALGO_PRIORITY_P,
    SCD_ALGO_AGING,
} scd_algo_t;

typedef struct {
    char name[32];
    uint32_t id;
    uint32_t at;
    uint32_t bt;
    uint32_t rem;
    uint32_t priority;
    uint32_t base_priority;
    uint32_t age_counter;
    uint32_t ct;
    uint32_t tat;
    uint32_t wt;
    uint32_t rt;
    uint32_t first_exec;
    bool started;
    bool completed;
} scd_sim_proc_t;

typedef struct {
    char name[16];
    uint32_t start;
    uint32_t end;
    bool is_idle;
} scd_gantt_slice_t;

typedef struct {
    scd_mode_t mode;
    scd_algo_t algo;
    uint32_t count;
    uint32_t pids[SCD_MAX_PROCS];
    scd_sim_proc_t procs[SCD_MAX_PROCS];
    uint32_t quantum;
    bool has_quantum;
    bool has_priority;
} scd_request_t;

bool scd_parse_args(int argc, char *argv[], scd_request_t *req);
const char *scd_algo_name(scd_algo_t algo);

bool scd_run_simulation(scd_request_t *req, bool interactive);
bool scd_run_live(const scd_request_t *req, uint32_t max_monitor_ticks);

void scd_print_results(const char *mode_str, const char *algo_str,
                       uint32_t quantum, bool show_quantum,
                       const scd_sim_proc_t *procs, uint32_t count,
                       const scd_gantt_slice_t *gantt, uint32_t gantt_count);

bool cmd_scd(int argc, char *argv[]);

#endif /* CMD_SCD_H */
