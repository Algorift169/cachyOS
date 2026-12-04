#include "kernel/process.h"
#include "arch/x86/gdt.h"
#include "kernel/log.h"
#include "lib/string.h"
#include "mm/vmm.h"

static process_t proc_table[PROCESS_MAX_PROCS];
static process_t *current_proc = NULL;

bool process_init(void) {
    memset(proc_table, 0, sizeof(proc_table));

    /* Initialize PID 1 as the bootstrap kernel process (Ring 0) */
    proc_table[0].pid = 1U;
    proc_table[0].state = PROC_RUNNING;
    strcpy(proc_table[0].name, "kernel");
    proc_table[0].page_dir_phys = vmm_get_kernel_pd_phys();
    proc_table[0].privilege_ring = 0U;

    uint32_t esp_val = 0U;
    __asm__ volatile("mov %%esp, %0" : "=r"(esp_val));
    proc_table[0].kernel_stack_top = esp_val;
    tss_set_kernel_stack(esp_val);

    current_proc = &proc_table[0];
    klog_ok("proc", "Process foundation initialized (current PID=%u, Ring 0)",
            current_proc->pid);
    return true;
}

process_t *process_get_current(void) {
    return current_proc;
}

uint32_t process_get_pid(void) {
    return (current_proc != NULL) ? current_proc->pid : 0U;
}

void process_exit(int32_t exit_code) {
    if (current_proc != NULL) {
        current_proc->exit_code = exit_code;
        if (current_proc->pid != 1U) {
            current_proc->state = PROC_ZOMBIE;
        }
    }
}
