#include "drivers/vga.h"
#include "kernel/process.h"
#include "kernel/scheduler.h"
#include "kernel/visualizer.h"

void visualizer_render_dashboard(void)
{
    vga_clear();
    vga_set_cursor(0, 0);
    vga_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    /* Exact 80-column header bar */
    vga_printf(" CachyOS Scheduler Dashboard | Policy: %-25s | PID: %-6u ",
               scheduler_get_policy_name(), process_get_pid());
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

    visualizer_render_process_table(2, 10);
    visualizer_render_gantt_chart(14);
    visualizer_render_stats(18);
    vga_set_cursor(22, 0);
}
