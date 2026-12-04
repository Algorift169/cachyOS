#include "kernel/syscall.h"
#include "arch/x86/gdt.h"
#include "arch/x86/idt.h"
#include "arch/x86/isr.h"
#include "drivers/keyboard.h"
#include "drivers/serial.h"
#include "drivers/timer.h"
#include "drivers/vga.h"
#include "fs/vfs.h"
#include "kernel/log.h"
#include "kernel/process.h"
#include "mm/vmm.h"

extern void isr_syscall(void);

typedef int32_t (*syscall_fn_t)(uint32_t a1, uint32_t a2, uint32_t a3,
                                uint32_t a4, uint32_t a5);

/* Validate pointer before dereferencing (Ring 3 readiness hook) */
static bool syscall_validate_ptr(uint32_t addr, uint32_t len) {
    if (addr == 0U) {
        return false;
    }
    if (addr + len < addr) {
        return false; /* Overflow */
    }
    /* When Ring 3 is active, also check user-space bounds and page permissions */
    if (vmm_get_physical_address(addr) == 0U) {
        return false;
    }
    return true;
}

static int32_t sys_exit(uint32_t status, uint32_t a2, uint32_t a3, uint32_t a4,
                        uint32_t a5) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    process_exit((int32_t)status);
    return 0;
}

static int32_t sys_write(uint32_t fd, uint32_t buf_addr, uint32_t count,
                         uint32_t a4, uint32_t a5) {
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(buf_addr, count)) {
        return -1;
    }
    const char *buf = (const char *)buf_addr;
    if (fd == 1U || fd == 2U) {
        vga_write_len(buf, count);
        serial_write_len(buf, count);
        return (int32_t)count;
    }
    return vfs_write((int)fd, buf, count);
}

static int32_t sys_read(uint32_t fd, uint32_t buf_addr, uint32_t count,
                        uint32_t a4, uint32_t a5) {
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(buf_addr, count)) {
        return -1;
    }
    char *buf = (char *)buf_addr;
    if (fd == 0U) {
        uint32_t read_cnt = 0U;
        while (read_cnt < count && keyboard_has_char()) {
            buf[read_cnt++] = keyboard_getchar();
        }
        return (int32_t)read_cnt;
    }
    return vfs_read((int)fd, buf, count);
}

static int32_t sys_open(uint32_t path_addr, uint32_t flags, uint32_t a3,
                        uint32_t a4, uint32_t a5) {
    (void)a3;
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(path_addr, 1U)) {
        return -1;
    }
    return vfs_open((const char *)path_addr, flags);
}

static int32_t sys_close(uint32_t fd, uint32_t a2, uint32_t a3, uint32_t a4,
                         uint32_t a5) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    return vfs_close((int)fd);
}

static int32_t sys_seek(uint32_t fd, uint32_t offset, uint32_t whence,
                        uint32_t a4, uint32_t a5) {
    (void)a4;
    (void)a5;
    return vfs_seek((int)fd, (int32_t)offset, (int)whence);
}

static int32_t sys_stat(uint32_t path_addr, uint32_t st_addr, uint32_t a3,
                        uint32_t a4, uint32_t a5) {
    (void)a3;
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(path_addr, 1U) ||
        !syscall_validate_ptr(st_addr, sizeof(vfs_stat_t))) {
        return -1;
    }
    return vfs_stat((const char *)path_addr, (vfs_stat_t *)st_addr) ? 0 : -1;
}

static int32_t sys_getpid(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                          uint32_t a5) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    return (int32_t)process_get_pid();
}

static int32_t sys_gettime(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                           uint32_t a5) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    return (int32_t)timer_get_uptime_ms();
}

static int32_t sys_mkdir(uint32_t path_addr, uint32_t a2, uint32_t a3,
                         uint32_t a4, uint32_t a5) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(path_addr, 1U)) {
        return -1;
    }
    return vfs_mkdir((const char *)path_addr) ? 0 : -1;
}

static int32_t sys_unlink(uint32_t path_addr, uint32_t a2, uint32_t a3,
                          uint32_t a4, uint32_t a5) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(path_addr, 1U)) {
        return -1;
    }
    return vfs_unlink((const char *)path_addr) ? 0 : -1;
}

static const syscall_fn_t syscall_table[SYS_MAX] = {
    [SYS_EXIT]    = sys_exit,
    [SYS_WRITE]   = sys_write,
    [SYS_READ]    = sys_read,
    [SYS_OPEN]    = sys_open,
    [SYS_CLOSE]   = sys_close,
    [SYS_SEEK]    = sys_seek,
    [SYS_STAT]    = sys_stat,
    [SYS_GETPID]  = sys_getpid,
    [SYS_GETTIME] = sys_gettime,
    [SYS_MKDIR]   = sys_mkdir,
    [SYS_UNLINK]  = sys_unlink,
};

void syscall_dispatch(registers_t *regs) {
    uint32_t num = regs->eax;
    if (num >= SYS_MAX || syscall_table[num] == 0) {
        regs->eax = (uint32_t)-1;
        return;
    }
    regs->eax = (uint32_t)syscall_table[num](regs->ebx, regs->ecx, regs->edx,
                                             regs->esi, regs->edi);
}

void syscall_init(void) {
    idt_set_gate((uint8_t)SYSCALL_VECTOR, (uint32_t)isr_syscall,
                 GDT_KERNEL_CODE_SEL, IDT_USER_INT_GATE);
    klog_ok("syscall", "Syscall dispatcher registered @ int 0x%02x (%u calls)",
            SYSCALL_VECTOR, SYS_MAX);
}
