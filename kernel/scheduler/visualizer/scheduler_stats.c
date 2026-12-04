#include "kernel/visualizer.h"
#include "drivers/vga.h"
#include "kernel/scheduler.h"

void visualizer_render_stats(uint8_t start_row) {
    sched_stats_t s;
    scheduler_get_stats(&s);

    vga_set_cursor(start_row, 0);
    vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    vga_printf("Scheduler Statistics:");
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

    vga_set_cursor((uint8_t)(start_row + 1U), 0);
    vga_printf("Ticks: %llu (Busy: %llu, Idle: %llu, Util: %u%%) | CSW: %u | Preempt: %u",
               s.total_ticks, s.busy_ticks, s.idle_ticks,
               sched_stats_cpu_util_pct(&s), s.total_context_switches,
               s.total_preemptions);

    vga_set_cursor((uint8_t)(start_row + 2U), 0);
    vga_printf("Completed: %u | Avg Wait: %u t | Avg Turn: %u t | Avg Resp: %u t | RQ: %u",
               s.completed_processes, sched_stats_avg_waiting(&s),
               sched_stats_avg_turnaround(&s), sched_stats_avg_response(&s),
               ready_queue_size(scheduler_get_ready_queue()));
}
