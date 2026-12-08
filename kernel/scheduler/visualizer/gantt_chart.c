#include "drivers/vga.h"
#include "kernel/scheduler.h"
#include "kernel/visualizer.h"
#include "lib/format.h"
#include "lib/string.h"

void visualizer_render_gantt_chart(uint8_t row)
{
    sched_gantt_entry_t entries[12];
    uint32_t n = scheduler_get_gantt(entries, 12U);

    vga_set_cursor(row, 0);
    vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    vga_printf("Gantt Timeline (recent %u slices):", n);
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

    uint8_t cur_row = (uint8_t)(row + 1U);
    vga_set_cursor(cur_row, 0);
    if (n == 0U)
    {
        vga_printf("(no context switches recorded yet)");
        return;
    }

    uint32_t col = 0U;
    for (uint32_t i = 0; i < n; i++)
    {
        char token[32];
        int len = snprintf(token, sizeof(token), "|P%u(%llu-%llu)", entries[i].pid,
                           entries[i].start_tick, entries[i].end_tick);
        if (len <= 0)
        {
            continue;
        }
        if (col + (uint32_t)len + 1U >= VGA_WIDTH)
        {
            vga_putchar('|');
            cur_row++;
            if (cur_row >= (uint8_t)(row + 3U))
            {
                break;
            }
            vga_set_cursor(cur_row, 0);
            col = 0U;
        }
        vga_write(token);
        col += (uint32_t)len;
    }
    if (col > 0U && col < VGA_WIDTH)
    {
        vga_putchar('|');
    }
}
