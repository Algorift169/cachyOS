#define __CACHYOS_KERNEL__
#include "arch/x86/gdt.h"
#include "arch/x86/idt.h"
#include "arch/x86/io.h"
#include "arch/x86/pic.h"
#include "cmd/shell.h"
#include "console/console.h"
#include "drivers/ata.h"
#include "drivers/blkdev.h"
#include "drivers/keyboard.h"
#include "drivers/serial.h"
#include "drivers/timer.h"
#include "drivers/vga.h"
#include "fs/blackhole.h"
#include "fs/cfs.h"
#include "fs/procfs.h"
#include "fs/ramfs.h"
#include "fs/vfs.h"
#include "kernel/auth.h"
#include "kernel/auth/login.h"
#include "kernel/cudo.h"
#include "kernel/cudo_auth.h"
#include "kernel/log.h"
#include "kernel/multiboot2.h"
#include "kernel/panic.h"
#include "kernel/process.h"
#include "kernel/recovery.h"
#include "kernel/rootfs.h"
#include "kernel/scheduler.h"
#include "kernel/service.h"
#include "kernel/session.h"
#include "kernel/syscall.h"
#include "kernel/tests.h"
#include "mm/heap.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include <stdint.h>

extern uint32_t _kernel_start;
extern uint32_t _kernel_end;

void kernel_main(uint32_t magic, uint32_t mb2_addr)
{
    vga_init();
    serial_init();

    klog_info("boot", "CachyOS");

    if (magic != MULTIBOOT2_BOOTLOADER_MAGIC)
    {
        PANIC("Invalid Multiboot2 magic: 0x%08x (expected 0x%08x)", magic,
              MULTIBOOT2_BOOTLOADER_MAGIC);
    }
    klog_ok("boot", "Multiboot2 magic verified (0x%08x), info @ 0x%08x", magic, mb2_addr);
    klog_info("kernel", "Kernel image: 0x%08x - 0x%08x (%u KiB)", (uint32_t)&_kernel_start,
              (uint32_t)&_kernel_end,
              ((uint32_t)&_kernel_end - (uint32_t)&_kernel_start + 1023U) / 1024U);

    gdt_init();
    idt_init();
    pic_init();
    timer_init(TIMER_DEFAULT_HZ);
    keyboard_init();

    if (!pmm_init(mb2_addr))
    {
        PANIC("PMM initialization failed");
    }
    if (!vmm_init())
    {
        PANIC("VMM paging initialization failed");
    }
    if (!heap_init())
    {
        PANIC("Kernel heap initialization failed");
    }

    cpu_sti();

    ata_init();
    if (!vfs_init())
    {
        PANIC("VFS initialization failed");
    }
    ramfs_register();
    cfs_register();
    procfs_register();
    blackhole_register();

    blkdev_t *hda = blkdev_find("hda");
    if (hda == NULL)
    {
        PANIC("No persistent OS storage device (hda) found");
    }
    if (!cfs_fsck("hda"))
    {
        PANIC("Persistent root filesystem integrity check failed");
    }
    if (!vfs_mount("cfs", "/", hda))
    {
        PANIC("Failed to mount CFS root filesystem on hda");
    }
    (void)vfs_mkdir("/ram");
    if (!vfs_mount("ramfs", "/ram", NULL))
    {
        PANIC("Failed to mount ramfs at /ram");
    }

    if (!process_init())
    {
        PANIC("Process foundation initialization failed");
    }
    if (!scheduler_init(SCHED_POLICY_RR))
    {
        PANIC("Scheduler initialization failed");
    }
    if (!rootfs_init_hierarchy())
    {
        PANIC("Persistent root hierarchy initialization failed");
    }
    kernel_log_enable_persistence();
    if (!cudo_init())
    {
        PANIC("CUDO security initialization failed");
    }
    if (!auth_init())
    {
        PANIC("Authentication storage initialization failed");
    }
#ifdef CACHYOS_TEST_MODE
    klog_info("auth", "test mode fixture begin");
    if (!auth_root_exists())
    {
        if (!auth_create_root("testroot", ""))
        {
            PANIC("Test authentication root fixture could not be created");
        }
    }
#endif
    if (!recovery_init())
    {
        PANIC("Recovery subsystem initialization failed");
    }
    syscall_init();

    klog_info("test", "Running kernel subsystem verification suite...");
    if (!test_memory_subsystems() || !test_filesystem_and_syscalls() ||
        !test_persistence_and_security() || !test_scheduler_and_multitasking() ||
        !test_shell_console())
    {
        PANIC("Kernel self-test suite failed");
    }

    klog_ok("boot", "CachyOS kernel foundation ready - ALL TESTS PASSED");

    kernel_log_stop_screen();
    console_init();

#ifdef CACHYOS_TEST_MODE
    auth_account_t test_account;
    if (!auth_get_account(1U, &test_account) || !session_create(&test_account))
    {
        PANIC("Test authentication fixture initialization failed");
    }
#else
    if (auth_root_corrupt())
    {
        vga_clear();
        vga_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
        vga_set_cursor(10, 20);
        vga_write("CORRUPT ROOT AUTH RECORD\n");
        vga_set_cursor(11, 20);
        vga_write("Root credentials were not modified. Reboot recovery required.");
        for (;;)
            cpu_hlt();
    }
    if (auth_first_boot_setup())
    {
        if (!login_first_boot_setup())
            PANIC("First boot setup failed");
    }
    else if (!login_screen())
    {
        PANIC("Authentication login failed");
    }
#endif

    shell_init();

    services_start_all();
    scheduler_enable(true);

    uint64_t last_dash_tick = 0ULL;
    for (;;)
    {
        uint64_t now = timer_get_ticks();
        if (now - last_dash_tick >= 10ULL)
        {
            last_dash_tick = now;
            console_render_dashboard();
        }
        process_yield();
        cpu_hlt();
    }
}
