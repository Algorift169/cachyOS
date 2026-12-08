#include "arch/x86/io.h"
#include "cmd/shell.h"
#include "cmd/signal.h"
#include "console/console.h"
#include "drivers/keyboard.h"
#include "drivers/timer.h"
#include "drivers/vga.h"
#include "kernel/process.h"
#include "kernel/scheduler.h"
#include "mm/pmm.h"

#include "lib/format.h"
#include "lib/string.h"

/*
 The calculation is precise — all kernel threads/daemons (idle, initd, logd, devmgr, iod, storaged,
 memd, consoled, cudod, blackhole, recoveryd) genuinely have the same 0.6% because:

  1. In CachyOS, every kernel thread is created with the same kernel_stack_size (8 KiB), which is
 0.6% of the ~1.3 MiB used physical memory.
  2. kernel (PID 1) runs on the boot stack (kernel_stack_size == 0), so it shows 0.0%.
  3. There is no per-process heap or user-space virtual address space yet — all kernel threads share
 the single kernel heap, so kernel_stack_size is the only per-process memory allocation tracked in
 pcb_t.

*/

static void live_draw_line(uint8_t row, const char *s, uint8_t color)
{
    volatile uint16_t *cells = (volatile uint16_t *)VGA_MEMORY;
    bool ended = false;
    for (uint8_t c = 0; c < VGA_WIDTH; c++)
    {
        char ch = ' ';
        if (!ended && s && s[c])
            ch = s[c];
        else
            ended = true;
        cells[(uint32_t)row * VGA_WIDTH + c] = (uint16_t)(uint8_t)ch | ((uint16_t)color << 8);
    }
}

static void proc_live(void)
{
    bool dashboard = console_dashboard_visible();
    console_set_editor_active(true);
    console_set_dashboard_visible(false);
    vga_clear();

    uint64_t last_tick = 0;
    bool quit = false;
    char line[96];
    while (!quit && !shell_signal_interrupted())
    {
        uint64_t now = timer_get_ticks();
        if (last_tick == 0 || (now - last_tick) >= 50ULL)
        {
            last_tick = now;
            live_draw_line(0, " CACHYOS PROC --LIVE  (press 'q' to quit)",
                           vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE));

            sched_stats_t st;
            scheduler_get_stats(&st);
            uint32_t total_mib = (uint32_t)(pmm_get_total_memory() >> 20);
            uint32_t free_mib = (uint32_t)(pmm_get_free_memory() >> 20);
            snprintf(line, sizeof(line), "Policy: %s | Ticks: %u | CSW: %u | Mem: %u/%u MiB free",
                     scheduler_get_policy_name(), (uint32_t)st.total_ticks,
                     st.total_context_switches, free_mib, total_mib);
            live_draw_line(1, line, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));
            live_draw_line(2, "", vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));
            live_draw_line(3, "PID  NAME         STATE   PRI  TICKS  CSW   %CPU  %MEM  %DISK",
                           vga_entry_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK));

            pcb_t *procs[PROCESS_MAX_PROCS];
            uint32_t count = process_list(procs, PROCESS_MAX_PROCS);
            uint32_t sum_ticks = 0;
            for (uint32_t i = 0; i < count; i++)
            {
                if (procs[i]->state != PROC_TERMINATED)
                {
                    sum_ticks += procs[i]->executed_ticks;
                }
            }
            if (sum_ticks == 0)
                sum_ticks = 1;
            uint32_t used_mem = (uint32_t)(pmm_get_total_memory() - pmm_get_free_memory());
            if (used_mem == 0)
                used_mem = 1;

            uint8_t row = 4;
            for (uint32_t i = 0; i < count && row < VGA_HEIGHT; i++)
            {
                pcb_t *p = procs[i];
                if (p->state == PROC_TERMINATED)
                    continue;
                uint32_t cpu_pct = (p->executed_ticks * 100U) / sum_ticks;
                uint32_t mem_tenths = (p->kernel_stack_size * 1000U) / used_mem;
                uint32_t disk_pct = 0U;
                snprintf(line, sizeof(line), "%-4u %-12s %-7s %-4u %-6u %-5u %3u%%  %2u.%u%% %3u%%",
                         p->pid, p->name, pcb_state_name(p->state), p->priority, p->executed_ticks,
                         p->context_switches, cpu_pct, mem_tenths / 10U, mem_tenths % 10U,
                         disk_pct);
                live_draw_line(row++, line, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));
            }
            while (row < VGA_HEIGHT)
            {
                live_draw_line(row++, "", vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));
            }
            vga_set_cursor(0, 0);
        }

        keyboard_event_t e;
        if (keyboard_get_event(&e))
        {
            if (e.pressed && e.key == KEY_CHAR && !e.ctrl &&
                (e.character == 'q' || e.character == 'Q'))
            {
                quit = true;
            }
        }
        else
        {
            cpu_hlt();
        }
    }

    while (keyboard_has_char())
        (void)keyboard_getchar();
    console_set_editor_active(false);
    console_set_dashboard_visible(dashboard);
    console_render_all();
}

bool cmd_proc(int argc, char *argv[])
{
    bool live = false;
    for (int i = 1; i < argc; i++)
    {
        if (shell_opt_has(argv[i], "help"))
        {
            console_write(
                "proc - show process details\nUsage: proc [options]\nOptions:\n  --live  Live "
                "auto-refreshing process monitor (like top)\n  --help  Show this help\n");
            return true;
        }
        if (shell_opt_has(argv[i], "live"))
        {
            live = true;
        }
    }
    if (live)
    {
        proc_live();
        return true;
    }
    (void)argc;
    (void)argv;

    pcb_t *procs[PROCESS_MAX_PROCS];
    uint32_t count = process_list(procs, PROCESS_MAX_PROCS);

    console_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    console_write("PID  NAME         STATE   PRI  TICKS  CSW\n");
    console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

    for (uint32_t i = 0; i < count; i++)
    {
        pcb_t *p = procs[i];
        if (p->state == PROC_TERMINATED)
        {
            continue;
        }
        console_printf("%-4u %-12s %-7s %-4u %-6u %u\n", p->pid, p->name, pcb_state_name(p->state),
                       p->priority, p->executed_ticks, p->context_switches);
    }
    return true;
}
