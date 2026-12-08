#include "arch/x86/io.h"
#include "drivers/timer.h"
#include "kernel/log.h"
#include "kernel/process.h"
#include "lib/string.h"
#include "mm/heap.h"
#include "mm/vmm.h"

static pcb_t pcb_table[PROCESS_MAX_PROCS];
static uint32_t next_pid = 1U;

void pcb_table_init(void)
{
    memset(pcb_table, 0, sizeof(pcb_table));
    next_pid = 1U;
}

static uint32_t pcb_alloc_unique_pid(void)
{
    for (;;)
    {
        uint32_t candidate = next_pid++;
        if (candidate == 0U)
        {
            candidate = next_pid++;
        }
        bool exists = false;
        for (uint32_t i = 0; i < PROCESS_MAX_PROCS; i++)
        {
            if (pcb_table[i].in_use && pcb_table[i].pid == candidate)
            {
                exists = true;
                break;
            }
        }
        if (!exists)
        {
            return candidate;
        }
    }
}

pcb_t *pcb_alloc(const char *name, uint32_t ppid, bool alloc_stack)
{
    uint32_t flags = cpu_irq_save();

    pcb_t *slot = NULL;
    for (uint32_t i = 0; i < PROCESS_MAX_PROCS; i++)
    {
        if (!pcb_table[i].in_use)
        {
            slot = &pcb_table[i];
            break;
        }
    }
    if (slot == NULL)
    {
        cpu_irq_restore(flags);
        klog_error("proc", "PCB table full (max=%u)", PROCESS_MAX_PROCS);
        return NULL;
    }

    uint8_t *stack = NULL;
    if (alloc_stack)
    {
        stack = (uint8_t *)kmalloc(PROCESS_STACK_SIZE);
        if (stack == NULL)
        {
            cpu_irq_restore(flags);
            klog_error("proc", "Failed to allocate %u B kernel stack", PROCESS_STACK_SIZE);
            return NULL;
        }
        memset(stack, 0, PROCESS_STACK_SIZE);
    }

    memset(slot, 0, sizeof(pcb_t));
    slot->in_use = true;
    slot->pid = pcb_alloc_unique_pid();
    slot->ppid = ppid;
    slot->state = PROC_NEW;
    if (name != NULL)
    {
        strncpy(slot->name, name, PROCESS_NAME_MAX - 1U);
        slot->name[PROCESS_NAME_MAX - 1U] = '\0';
    }
    else
    {
        strcpy(slot->name, "unnamed");
    }

    slot->page_dir_phys = vmm_get_kernel_pd_phys();
    slot->privilege_ring = 0U;
    slot->priority = PROCESS_PRIO_DEFAULT;
    slot->base_priority = PROCESS_PRIO_DEFAULT;

    uint64_t now = timer_get_ticks();
    slot->creation_tick = now;
    slot->arrival_tick = now;

    if (alloc_stack)
    {
        slot->kernel_stack_base = stack;
        slot->kernel_stack_size = PROCESS_STACK_SIZE;
        slot->kernel_stack_top = ((uint64_t)(uintptr_t)stack + PROCESS_STACK_SIZE) & ~0x0FULL;
    }

    cpu_irq_restore(flags);
    return slot;
}

void pcb_free(pcb_t *proc)
{
    if (proc == NULL || !proc->in_use)
    {
        return;
    }
    uint32_t flags = cpu_irq_save();
    if (proc->kernel_stack_base != NULL)
    {
        kfree(proc->kernel_stack_base);
        proc->kernel_stack_base = NULL;
    }
    memset(proc, 0, sizeof(pcb_t));
    cpu_irq_restore(flags);
}

bool pcb_is_valid_transition(proc_state_t from, proc_state_t to)
{
    switch (from)
    {
    case PROC_NEW:
        return (to == PROC_READY || to == PROC_TERMINATED);
    case PROC_READY:
        return (to == PROC_RUNNING || to == PROC_BLOCKED || to == PROC_TERMINATED);
    case PROC_RUNNING:
        return (to == PROC_READY || to == PROC_BLOCKED || to == PROC_TERMINATED);
    case PROC_BLOCKED:
        return (to == PROC_READY || to == PROC_TERMINATED);
    case PROC_TERMINATED:
        return false;
    default:
        return false;
    }
}

bool pcb_set_state(pcb_t *proc, proc_state_t next_state)
{
    if (proc == NULL || !proc->in_use)
    {
        return false;
    }
    if (proc->state == next_state)
    {
        return true;
    }
    if (!pcb_is_valid_transition(proc->state, next_state))
    {
        klog_warn("proc", "Invalid state transition for PID %u: %s -> %s", proc->pid,
                  pcb_state_name(proc->state), pcb_state_name(next_state));
        return false;
    }
    proc->state = next_state;
    return true;
}

const char *pcb_state_name(proc_state_t state)
{
    switch (state)
    {
    case PROC_NEW:
        return "NEW";
    case PROC_READY:
        return "READY";
    case PROC_RUNNING:
        return "RUNNING";
    case PROC_BLOCKED:
        return "BLOCKED";
    case PROC_TERMINATED:
        return "TERM";
    default:
        return "UNKNOWN";
    }
}

void pcb_init_context(pcb_t *proc, proc_entry_t entry, void *arg, void (*trampoline)(void))
{
    if (proc == NULL || proc->kernel_stack_top == 0U)
    {
        return;
    }
    proc->entry_point = entry;
    proc->arg = arg;

    memset(&proc->context, 0, sizeof(cpu_context_t));
    proc->context.rsp = proc->kernel_stack_top;
    proc->context.rbp = 0ULL;
    proc->context.rip = (uint64_t)(uintptr_t)trampoline;
    proc->context.rflags = 0x00000202ULL; /* IF=1, reserved bit 1=1 */
}

pcb_t *pcb_get_slot(uint32_t index)
{
    if (index >= PROCESS_MAX_PROCS)
    {
        return NULL;
    }
    return &pcb_table[index];
}
