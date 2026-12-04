#ifndef KERNEL_PROCESS_H
#define KERNEL_PROCESS_H

#include <stdbool.h>
#include <stdint.h>

#define PROCESS_MAX_PROCS 32

typedef enum {
    PROC_UNUSED = 0,
    PROC_READY = 1,
    PROC_RUNNING = 2,
    PROC_BLOCKED = 3,
    PROC_ZOMBIE = 4,
} proc_state_t;

typedef struct {
    uint32_t pid;
    proc_state_t state;
    char name[32];
    uint32_t page_dir_phys;
    uint32_t kernel_stack_top;
    int32_t exit_code;
    uint8_t privilege_ring;
} process_t;

bool process_init(void);
process_t *process_get_current(void);
uint32_t process_get_pid(void);
void process_exit(int32_t exit_code);

#endif /* KERNEL_PROCESS_H */
