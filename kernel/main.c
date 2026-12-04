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
#include "kernel/cudo.h"
#include "kernel/log.h"
#include "kernel/multiboot2.h"
#include "kernel/panic.h"
#include "kernel/process.h"
#include "kernel/recovery.h"
#include "kernel/rootfs.h"
#include "kernel/scheduler.h"
#include "kernel/service.h"
#include "kernel/syscall.h"
#include "kernel/tests.h"
#include "mm/heap.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include <stdint.h>

extern uint32_t _kernel_start;
extern uint32_t _kernel_end;

void kernel_main(uint32_t magic, uint32_t mb2_addr) {
    vga_init();
    serial_init();

    vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    kprintf("============================================================\n");
    kprintf("  CachyOS 32-bit Operating System (i386)\n");
    kprintf("============================================================\n");
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

    if (magic != MULTIBOOT2_BOOTLOADER_MAGIC) {
        PANIC("Invalid Multiboot2 magic: 0x%08x (expected 0x%08x)",
              magic, MULTIBOOT2_BOOTLOADER_MAGIC);
    }
    klog_ok("boot", "Multiboot2 magic verified (0x%08x), info @ 0x%08x",
            magic, mb2_addr);
    klog_info("kernel", "Kernel image: 0x%08x - 0x%08x (%u KiB)",
              (uint32_t)&_kernel_start, (uint32_t)&_kernel_end,
              ((uint32_t)&_kernel_end - (uint32_t)&_kernel_start + 1023U) / 1024U);

    gdt_init();
    idt_init();
    pic_init();
    timer_init(TIMER_DEFAULT_HZ);
    keyboard_init();

    if (!pmm_init(mb2_addr)) {
        PANIC("PMM initialization failed");
    }
    if (!vmm_init()) {
        PANIC("VMM paging initialization failed");
    }
    if (!heap_init()) {
        PANIC("Kernel heap initialization failed");
    }

    cpu_sti();

    ata_init();
    if (!vfs_init()) {
        PANIC("VFS initialization failed");
    }
    ramfs_register();
    cfs_register();
    procfs_register();
    blackhole_register();

    blkdev_t *hda = blkdev_find("hda");
    if (hda == NULL) {
        PANIC("No persistent OS storage device (hda) found");
    }
    if (!cfs_fsck("hda")) {
        PANIC("Persistent root filesystem integrity check failed");
    }
    if (!vfs_mount("cfs", "/", hda)) {
        PANIC("Failed to mount CFS root filesystem on hda");
    }
    (void)vfs_mkdir("/ram");
    if (!vfs_mount("ramfs", "/ram", NULL)) {
        PANIC("Failed to mount ramfs at /ram");
    }

    if (!process_init()) {
        PANIC("Process foundation initialization failed");
    }
    if (!scheduler_init(SCHED_POLICY_RR)) {
        PANIC("Scheduler initialization failed");
    }
    if (!rootfs_init_hierarchy()) {
        PANIC("Persistent root hierarchy initialization failed");
    }
    if (!cudo_init()) {
        PANIC("CUDO security initialization failed");
    }
    if (!recovery_init()) {
        PANIC("Recovery subsystem initialization failed");
    }
    syscall_init();

    klog_info("test", "Running kernel subsystem verification suite...");
    if (!test_memory_subsystems() || !test_filesystem_and_syscalls() ||
        !test_persistence_and_security() ||
        !test_scheduler_and_multitasking() ||
        !test_shell_console()) {
        PANIC("Kernel self-test suite failed");
    }

    klog_ok("boot", "CachyOS kernel foundation ready - ALL TESTS PASSED");

    console_init();
    shell_init();

    services_start_all();
    if (!test_services_and_daemons()) {
        PANIC("Background services verification failed");
    }
    scheduler_enable(true);

    uint64_t last_dash_tick = 0ULL;
    for (;;) {
        uint64_t now = timer_get_ticks();
        if (now - last_dash_tick >= 10ULL) {
            last_dash_tick = now;
            console_render_dashboard();
        }
        process_yield();
        cpu_hlt();
    }
}
