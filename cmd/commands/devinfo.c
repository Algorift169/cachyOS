#include "cmd/shell.h"
#include "console/console.h"
#include "drivers/blkdev.h"
#include "kernel/service.h"

bool cmd_devinfo(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++)
    {
        if (shell_opt_has(argv[i], "help"))
        {
            console_write("devinfo - show block devices\nUsage: devinfo [--help]\nOptions:\n  "
                          "--help  Show this help\n");
            return true;
        }
    }
    (void)argc;
    (void)argv;

    blkdev_t *hda = blkdev_find("hda");
    console_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    console_write("Detected Hardware Devices:\n");
    console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    console_printf("  hda     : %s\n", hda != NULL ? "ATA PIO (online)" : "missing");
    console_write("  ps2_kbd : PS/2 Keyboard IRQ1 (online)\n");
    console_write("  pit     : 8254 PIT 100 Hz IRQ0 (online)\n");
    console_write("  vga     : VGA Text Mode 80x25 (online)\n");
    console_printf("  net0    : %s\n", netd_is_available() ? "online" : "unavailable (no NIC)");
    return true;
}
