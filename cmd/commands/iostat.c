#include "cmd/shell.h"
#include "console/console.h"
#include "drivers/blkdev.h"
#include "kernel/service.h"

bool cmd_iostat(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++)
    {
        if (shell_opt_has(argv[i], "help"))
        {
            console_write("iostat - show disk I/O statistics\nUsage: iostat [--help]\nOptions:\n  "
                          "--help  Show this help\n");
            return true;
        }
    }
    (void)argc;
    (void)argv;

    io_stats_t io = iod_get_stats();
    blackhole_stats_t bh = blackhole_service_get_stats();
    blkdev_t *hda = blkdev_find("hda");

    console_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    console_write("I/O & Storage Statistics:\n");
    console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    console_printf("  iod requests : %u (errors: %u)\n", (uint32_t)io.io_requests,
                   (uint32_t)io.io_errors);
    console_printf("  kbd events   : %u\n", (uint32_t)io.kbd_events);
    console_printf("  blackhole    : %u ops, %u bytes\n", (uint32_t)bh.discard_ops,
                   (uint32_t)bh.discard_bytes);
    if (hda != NULL)
    {
        console_printf("  hda          : %u blocks x %u B\n", (uint32_t)hda->total_blocks,
                       hda->block_size);
    }
    return true;
}
