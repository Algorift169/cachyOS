#include "cmd/shell.h"
#include "console/console.h"
#include "kernel/process.h"
#include "kernel/scheduler.h"
#include "mm/pmm.h"

bool cmd_top(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++)
    {
        if (shell_opt_has(argv[i], "help"))
        {
            console_write("top - live process monitor\nUsage: top [--help]\nOptions:\n  --help  "
                          "Show this help\n");
            return true;
        }
    }
    (void)argc;
    (void)argv;

    sched_stats_t st;
    scheduler_get_stats(&st);
    uint32_t total_mib = (uint32_t)(pmm_get_total_memory() >> 20);
    uint32_t free_mib = (uint32_t)(pmm_get_free_memory() >> 20);

    console_printf("Policy: %s | Ticks: %u | CSW: %u\n", scheduler_get_policy_name(),
                   (uint32_t)st.total_ticks, st.total_context_switches);
    console_printf("Mem: %u/%u MiB free\n", free_mib, total_mib);
    return cmd_ps(0, NULL);
}
