#ifndef KERNEL_PROCESS_H
#define KERNEL_PROCESS_H

#include "arch/x86/context.h"
#include <stdbool.h>
#include <stdint.h>

#define PROCESS_MAX_PROCS   32U
#define PROCESS_STACK_SIZE  16384U /* 16 KiB per-process kernel stack */
#define PROCESS_NAME_MAX    32U
#define PROCESS_PRIO_HIGHEST 0U
#define PROCESS_PRIO_DEFAULT 2U
#define PROCESS_PRIO_LOWEST  7U

typedef enum {
    PROC_NEW = 0,
    PROC_READY = 1,
    PROC_RUNNING = 2,
    PROC_BLOCKED = 3,
    PROC_TERMINATED = 4,
} proc_state_t;

typedef void (*proc_entry_t)(void *arg);

typedef struct pcb {
    /* Identity */
    uint32_t pid;
    uint32_t ppid;
    char name[PROCESS_NAME_MAX];
    bool in_use;
    bool is_idle;

    /* Execution state */
    proc_state_t state;
    cpu_context_t context;
    uint8_t *kernel_stack_base;
    uint64_t kernel_stack_top;
    uint32_t kernel_stack_size;
    proc_entry_t entry_point;
    void *arg;
    uint64_t page_dir_phys;
    uint8_t privilege_ring;

    /* Scheduling metadata (lower numeric priority = higher priority) */
    uint32_t priority;
    uint32_t base_priority;
    uint32_t age_ticks;
    uint64_t arrival_tick;
    uint32_t burst_estimate;
    uint32_t remaining_burst;
    uint32_t executed_ticks;
    uint32_t waiting_ticks;
    uint32_t turnaround_ticks;
    uint32_t response_ticks;
    uint64_t first_start_tick;
    uint64_t last_scheduled_tick;
    bool has_started;
    uint32_t quantum_remaining;

    /* Management information */
    int32_t exit_code;
    uint64_t creation_tick;
    uint64_t termination_tick;
    uint32_t context_switches;
} pcb_t;

typedef pcb_t process_t;

/* Low-level PCB helpers (kernel/process/pcb.c) */
void pcb_table_init(void);
pcb_t *pcb_alloc(const char *name, uint32_t ppid, bool alloc_stack);
void pcb_free(pcb_t *proc);
bool pcb_is_valid_transition(proc_state_t from, proc_state_t to);
bool pcb_set_state(pcb_t *proc, proc_state_t next_state);
const char *pcb_state_name(proc_state_t state);
void pcb_init_context(pcb_t *proc, proc_entry_t entry, void *arg,
                      void (*trampoline)(void));
pcb_t *pcb_get_slot(uint32_t index);

/* Public process management API (kernel/process/process.c) */
bool process_init(void);
int32_t process_create(const char *name, proc_entry_t entry, void *arg,
                       uint32_t priority, uint32_t burst_estimate);
bool process_terminate(uint32_t pid, int32_t exit_code);
void process_yield(void);
bool process_block(uint32_t pid);
bool process_unblock(uint32_t pid);
pcb_t *process_get_by_pid(uint32_t pid);
pcb_t *process_get_current(void);
void process_set_current(pcb_t *proc);
uint32_t process_get_pid(void);
uint32_t process_get_count(void);
uint32_t process_list(pcb_t **out, uint32_t max_count);
uint32_t process_reap_terminated(void);
void process_exit(int32_t exit_code);

#endif /* KERNEL_PROCESS_H */
