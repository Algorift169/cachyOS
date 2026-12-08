#include "cmd/commands/scd/scd.h"
#include "cmd/shell.h"
#include "console/console.h"
#include "kernel/scheduler.h"
#include "lib/string.h"

static void print_scd_help(void)
{
    console_write("CACHYOS SCHEDULING CONTROL & DEMONSTRATION\n\n");
    console_write("USAGE:\n");
    console_write("  scd live <algo> <PID...> [options]\n");
    console_write("  scd sim <algo> <NAME ID...> [options]\n\n");
    console_write("ALGORITHMS:\n");
    console_write("  fcfs, sjf, srtf, rr, priority, priority-p, aging\n\n");
    console_write("OPTIONS:\n");
    console_write("  --quantum <value>      (required for rr)\n");
    console_write("  --priority <P1 P2...>  (for priority/aging)\n\n");
    console_write("COMMANDS:\n");
    console_write("  scd help | scd list | scd status\n");
    console_write("  scd pnal | scd hide\n");
}

bool cmd_scd(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++)
    {
        if (shell_opt_has(argv[i], "help"))
        {
            console_write("scd - scheduler simulator and live monitor\nUsage: scd <subcommand> "
                          "[--help]\nOptions:\n  --help  Show this help\n");
            return true;
        }
    }
    if (argc == 2 && strcmp(argv[1], "hide") == 0)
    {
        console_set_dashboard_visible(false);
        console_write("Scheduler panel hidden; terminal expanded to full width.\n");
        return true;
    }
    if (argc == 2 && strcmp(argv[1], "pnal") == 0)
    {
        console_set_dashboard_visible(true);
        console_write("Scheduler panel opened.\n");
        return true;
    }

    scd_request_t req;
    if (!scd_parse_args(argc, argv, &req))
    {
        return false;
    }

    switch (req.mode)
    {
    case SCD_MODE_HELP:
        print_scd_help();
        return true;
    case SCD_MODE_LIST:
        console_write("Supported algorithms:\n");
        console_write("  fcfs, sjf, srtf, rr, priority, priority-p, aging\n");
        return true;
    case SCD_MODE_STATUS:
        console_printf("Current kernel scheduler policy: %s\n", scheduler_get_policy_name());
        return true;
    case SCD_MODE_SIM:
        return scd_run_simulation(&req, true);
    case SCD_MODE_LIVE:
        return scd_run_live(&req, 50U);
    default:
        return false;
    }
}
