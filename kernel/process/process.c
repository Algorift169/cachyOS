#include "kernel/process.h"
#include "arch/x86/gdt.h"
#include "arch/x86/io.h"
#include "drivers/timer.h"
#include "kernel/log.h"
#include "kernel/scheduler.h"
#include <stddef.h>

static pcb_t *current_proc = NULL;

static void process_entry_trampoline(void)
{
    cpu_sti();
    pcb_t *self = process_get_current();
    if (self != NULL && self->entry_point != NULL)
    {
        self->entry_point(self->arg);
    }
    process_terminate(process_get_pid(), 0);
    scheduler_schedule();

    for (;;)
    {
        cpu_hlt();
    }
}

bool process_init(void)
{
    pcb_table_init();

    /* PID 1: bootstrap kernel process (uses existing boot stack) */
    pcb_t *kproc = pcb_alloc("kernel", 0U, false);
    if (kproc == NULL)
    {
        return false;
    }
    kproc->state = PROC_RUNNING;
    kproc->has_started = true;
    kproc->first_start_tick = timer_get_ticks();

    uint64_t rsp_val = 0ULL;
    __asm__ volatile("mov %%rsp, %0" : "=r"(rsp_val));
    kproc->kernel_stack_top = rsp_val;
    tss_set_kernel_stack(rsp_val);

    current_proc = kproc;
    klog_ok("proc", "Process manager initialized (PID=%u '%s', Ring 0)", kproc->pid, kproc->name);
    return true;
}

int32_t process_create(const char *name, proc_entry_t entry, void *arg, uint32_t priority,
                       uint32_t burst_estimate)
{
    if (entry == NULL)
    {
        return -1;
    }
    if (priority > PROCESS_PRIO_LOWEST)
    {
        priority = PROCESS_PRIO_LOWEST;
    }

    uint32_t ppid = process_get_pid();
    pcb_t *proc = pcb_alloc(name, ppid, true);
    if (proc == NULL)
    {
        return -1;
    }

    proc->priority = priority;
    proc->base_priority = priority;
    proc->burst_estimate = (burst_estimate > 0U) ? burst_estimate : 1U;
    proc->remaining_burst = proc->burst_estimate;

    pcb_init_context(proc, entry, arg, process_entry_trampoline);

    if (!pcb_set_state(proc, PROC_READY))
    {
        pcb_free(proc);
        return -1;
    }

    if (!scheduler_add_process(proc))
    {
        pcb_free(proc);
        return -1;
    }

    return (int32_t)proc->pid;
}

bool process_terminate(uint32_t pid, int32_t exit_code)
{
    pcb_t *proc = process_get_by_pid(pid);
    if (proc == NULL || proc->pid <= 2U)
    {
        return false;
    }

    uint32_t flags = cpu_irq_save();
    if (proc->state == PROC_TERMINATED)
    {
        cpu_irq_restore(flags);
        return false;
    }

    proc->exit_code = exit_code;
    proc->termination_tick = timer_get_ticks();
    proc->turnaround_ticks = (uint32_t)(proc->termination_tick - proc->arrival_tick);
    if (proc->turnaround_ticks >= proc->executed_ticks)
    {
        proc->waiting_ticks = proc->turnaround_ticks - proc->executed_ticks;
    }

    scheduler_remove_process(proc);
    (void)pcb_set_state(proc, PROC_TERMINATED);
    scheduler_on_process_terminated(proc);

    bool is_self = (proc == current_proc);
    cpu_irq_restore(flags);

    if (is_self)
    {
        scheduler_schedule();
    }
    return true;
}

void process_yield(void)
{
    scheduler_yield();
}

bool process_block(uint32_t pid)
{
    pcb_t *proc = process_get_by_pid(pid);
    if (proc == NULL || proc->pid <= 2U)
    {
        return false;
    }

    uint32_t flags = cpu_irq_save();
    if (proc->state != PROC_RUNNING && proc->state != PROC_READY)
    {
        cpu_irq_restore(flags);
        return false;
    }
    scheduler_remove_process(proc);
    bool ok = pcb_set_state(proc, PROC_BLOCKED);
    bool is_self = (proc == current_proc);
    cpu_irq_restore(flags);

    if (ok && is_self)
    {
        scheduler_schedule();
    }
    return ok;
}

bool process_unblock(uint32_t pid)
{
    pcb_t *proc = process_get_by_pid(pid);
    if (proc == NULL)
    {
        return false;
    }

    uint32_t flags = cpu_irq_save();
    if (proc->state != PROC_BLOCKED)
    {
        cpu_irq_restore(flags);
        return false;
    }
    if (!pcb_set_state(proc, PROC_READY))
    {
        cpu_irq_restore(flags);
        return false;
    }
    bool ok = scheduler_add_process(proc);
    cpu_irq_restore(flags);
    return ok;
}

pcb_t *process_get_by_pid(uint32_t pid)
{
    for (uint32_t i = 0; i < PROCESS_MAX_PROCS; i++)
    {
        pcb_t *p = pcb_get_slot(i);
        if (p != NULL && p->in_use && p->pid == pid)
        {
            return p;
        }
    }
    return NULL;
}

pcb_t *process_get_current(void)
{
    return current_proc;
}

void process_set_current(pcb_t *proc)
{
    current_proc = proc;
    if (proc != NULL && proc->kernel_stack_top != 0U)
    {
        tss_set_kernel_stack(proc->kernel_stack_top);
    }
}

uint32_t process_get_pid(void)
{
    return (current_proc != NULL) ? current_proc->pid : 0U;
}

uint32_t process_get_count(void)
{
    uint32_t count = 0U;
    for (uint32_t i = 0; i < PROCESS_MAX_PROCS; i++)
    {
        pcb_t *p = pcb_get_slot(i);
        if (p != NULL && p->in_use)
        {
            count++;
        }
    }
    return count;
}

uint32_t process_list(pcb_t **out, uint32_t max_count)
{
    if (out == NULL || max_count == 0U)
    {
        return 0U;
    }
    uint32_t n = 0U;
    for (uint32_t i = 0; i < PROCESS_MAX_PROCS && n < max_count; i++)
    {
        pcb_t *p = pcb_get_slot(i);
        if (p != NULL && p->in_use)
        {
            out[n++] = p;
        }
    }
    return n;
}

uint32_t process_reap_terminated(void)
{
    uint32_t reaped = 0U;
    uint32_t flags = cpu_irq_save();
    for (uint32_t i = 0; i < PROCESS_MAX_PROCS; i++)
    {
        pcb_t *p = pcb_get_slot(i);
        if (p != NULL && p->in_use && p != current_proc && p->state == PROC_TERMINATED &&
            p->pid > 2U)
        {
            pcb_free(p);
            reaped++;
        }
    }
    cpu_irq_restore(flags);
    return reaped;
}

void process_exit(int32_t exit_code)
{
    uint32_t pid = process_get_pid();
    if (pid > 2U)
    {
        (void)process_terminate(pid, exit_code);
    }
    else if (current_proc != NULL)
    {
        current_proc->exit_code = exit_code;
    }
}
