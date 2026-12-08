#include "drivers/vga.h"
#include "kernel/process.h"
#include "kernel/visualizer.h"

void visualizer_render_process_table(uint8_t start_row, uint8_t max_rows)
{
    pcb_t *procs[PROCESS_MAX_PROCS];
    uint32_t count = process_list(procs, PROCESS_MAX_PROCS);

    vga_set_cursor(start_row, 0);
    vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    vga_printf("PID  NAME             STATE   PRIO  BURST  REM    EXEC   WAIT   TURN   CSW");
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

    uint8_t row = (uint8_t)(start_row + 1U);
    for (uint32_t i = 0; i < count && (row - start_row - 1U) < max_rows; i++)
    {
        const pcb_t *p = procs[i];
        vga_set_cursor(row++, 0);
        if (p->state == PROC_RUNNING)
        {
            vga_set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
        }
        else if (p->state == PROC_READY)
        {
            vga_set_color(VGA_COLOR_YELLOW, VGA_COLOR_BLACK);
        }
        else
        {
            vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
        }
        vga_printf("%-4u %-16s %-7s %-5u %-6u %-6u %-6u %-6u %-6u %-4u", p->pid, p->name,
                   pcb_state_name(p->state), p->priority, p->burst_estimate, p->remaining_burst,
                   p->executed_ticks, p->waiting_ticks, p->turnaround_ticks, p->context_switches);
    }
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
}
