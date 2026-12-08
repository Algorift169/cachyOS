#include "cmd/shell.h"
#include "console/console.h"
#include "mm/pmm.h"

bool cmd_meminfo(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++)
    {
        if (shell_opt_has(argv[i], "help"))
        {
            console_write("meminfo - show physical and heap memory usage\nUsage: meminfo "
                          "[--help]\nOptions:\n  --help  Show this help\n");
            return true;
        }
    }
    (void)argc;
    (void)argv;

    uint32_t total_kib = (uint32_t)(pmm_get_total_memory() >> 10);
    uint32_t free_kib = (uint32_t)(pmm_get_free_memory() >> 10);
    uint32_t used_kib = (total_kib > free_kib) ? (total_kib - free_kib) : 0U;

    console_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    console_write("Physical Memory (PMM):\n");
    console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    console_printf("  Total : %u MiB (%u KiB)\n", total_kib / 1024U, total_kib);
    console_printf("  Free  : %u MiB (%u KiB)\n", free_kib / 1024U, free_kib);
    console_printf("  Used  : %u KiB\n", used_kib);
    return true;
}
