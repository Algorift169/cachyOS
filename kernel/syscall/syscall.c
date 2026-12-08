#include "arch/x86/gdt.h"
#include "arch/x86/idt.h"
#include "arch/x86/isr.h"
#include "kernel/log.h"
#include "mm/vmm.h"
#include "syscall_internal.h"

extern void isr_syscall(void);

typedef int32_t (*syscall_fn_t)(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5);

bool syscall_validate_ptr(uint32_t addr, uint32_t len)

{
    if (addr == 0U)
    {
        return false;
    }
    if (addr + len < addr)
    {
        return false; /* Overflow */
    }
    /* When Ring 3 is active, also check user-space bounds and page permissions */
    if (vmm_get_physical_address(addr) == 0U)
    {
        return false;
    }
    return true;
}

static const syscall_fn_t syscall_table[SYS_MAX] =

    {
        [SYS_EXIT] = sys_exit,   [SYS_WRITE] = sys_write,   [SYS_READ] = sys_read,
        [SYS_OPEN] = sys_open,   [SYS_CLOSE] = sys_close,   [SYS_SEEK] = sys_seek,
        [SYS_STAT] = sys_stat,   [SYS_GETPID] = sys_getpid, [SYS_GETTIME] = sys_gettime,
        [SYS_MKDIR] = sys_mkdir, [SYS_UNLINK] = sys_unlink,
};

void syscall_dispatch(registers_t *regs)
{
    uint32_t num = (uint32_t)regs->rax;
    if (num >= SYS_MAX || syscall_table[num] == 0)
    {
        regs->rax = (uint64_t)(int64_t)-1;
        return;
    }
    regs->rax = (uint64_t)(uint32_t)syscall_table[num]((uint32_t)regs->rbx, (uint32_t)regs->rcx,
                                                       (uint32_t)regs->rdx, (uint32_t)regs->rsi,
                                                       (uint32_t)regs->rdi);
}

void syscall_init(void)
{
    idt_set_gate((uint8_t)SYSCALL_VECTOR, (uint64_t)(uintptr_t)isr_syscall, GDT_KERNEL_CODE_SEL,
                 IDT_USER_INT_GATE);
    klog_ok("syscall", "Syscall dispatcher registered @ int 0x%02x (%u calls)", SYSCALL_VECTOR,
            SYS_MAX);
}
