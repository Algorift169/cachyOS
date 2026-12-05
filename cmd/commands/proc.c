#include "cmd/shell.h"
#include "console/console.h"
#include "kernel/process.h"

bool cmd_proc(int argc, char *argv[]) {
    for (int i = 1; i < argc; i++) {
        if (shell_opt_has(argv[i], "help")) {
            console_write("proc - show process details\nUsage: proc [pid] [--help]\nOptions:\n  --help  Show this help\n");
            return true;
        }
    }
    (void)argc;
    (void)argv;

    pcb_t *procs[PROCESS_MAX_PROCS];
    uint32_t count = process_list(procs, PROCESS_MAX_PROCS);

    console_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    console_write("PID  NAME         STATE   PRI  TICKS  CSW\n");
    console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

    for (uint32_t i = 0; i < count; i++) {
        pcb_t *p = procs[i];
        if (p->state == PROC_TERMINATED) {
            continue;
        }
        console_printf("%-4u %-12s %-7s %-4u %-6u %u\n",
                       p->pid, p->name, pcb_state_name(p->state),
                       p->priority, p->executed_ticks, p->context_switches);
    }
    return true;
}
