#include "cmd/commands/pg/pg.h"
#include "console/console.h"
#include "lib/string.h"

static void pg_print_help(void)
{
    console_write("pg - x86_64 paging inspection and diagnostics\n");
    console_write("Usage: pg <subcommand> [options]\n\n");
    console_write("Subcommands & Options:\n");
    console_write("  status [--help]\n");
    console_write("      Display active CPU and paging configuration\n");
    console_write("  stats  [--help]\n");
    console_write("      Display page-table, mapping, and TLB statistics\n");
    console_write("  map    [<start> <end>] [--limit <n>] [--all] [--help]\n");
    console_write("      Display active virtual-to-physical mappings\n");
    console_write("  walk   [--verbose|-v] <virtual_address> [--help]\n");
    console_write("      Perform hardware-format page-table walk\n");
    console_write("  tables [--level <1..5>] [--verbose|-v] [--help]\n");
    console_write("      Inspect active page-table hierarchy\n");
    console_write("  faults [--history] [--count] [--help]\n");
    console_write("      Display page-fault diagnostics\n");
    console_write("  frames [--verbose|-v] [--help]\n");
    console_write("      Display physical frame allocator statistics\n");
    console_write("  check  [--verbose|-v] [--level <1..5>] [--help]\n");
    console_write("      Perform read-only paging integrity checks\n");
    console_write("  help   [subcommand]\n");
    console_write("      Show this help or help for a subcommand\n");
}

static bool pg_dispatch_subcommand(const char *sub, int sub_argc, char *sub_argv[])
{
    if (strcmp(sub, "status") == 0)
    {
        return pg_cmd_status(sub_argc, sub_argv);
    }
    if (strcmp(sub, "stats") == 0)
    {
        return pg_cmd_stats(sub_argc, sub_argv);
    }
    if (strcmp(sub, "map") == 0)
    {
        return pg_cmd_map(sub_argc, sub_argv);
    }
    if (strcmp(sub, "walk") == 0)
    {
        return pg_cmd_walk(sub_argc, sub_argv);
    }
    if (strcmp(sub, "tables") == 0)
    {
        return pg_cmd_tables(sub_argc, sub_argv);
    }
    if (strcmp(sub, "faults") == 0)
    {
        return pg_cmd_faults(sub_argc, sub_argv);
    }
    if (strcmp(sub, "frames") == 0)
    {
        return pg_cmd_frames(sub_argc, sub_argv);
    }
    if (strcmp(sub, "check") == 0)
    {
        return pg_cmd_check(sub_argc, sub_argv);
    }
    return false;
}

bool cmd_pg(int argc, char *argv[])
{
    if (argc < 2 || strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)
    {
        pg_print_help();
        return true;
    }

    if (strcmp(argv[1], "help") == 0)
    {
        if (argc >= 3)
        {
            char help_flag[] = "--help";
            char *help_argv[3] = {argv[2], help_flag, (char *)0};
            if (strcmp(argv[2], "help") == 0)
            {
                pg_print_help();
                return true;
            }
            if (pg_dispatch_subcommand(argv[2], 2, help_argv))
            {
                return true;
            }
            console_printf("pg: unknown subcommand '%s'\n", argv[2]);
            pg_print_help();
            return false;
        }
        pg_print_help();
        return true;
    }

    const char *sub = argv[1];
    if (strcmp(sub, "status") == 0 || strcmp(sub, "stats") == 0 || strcmp(sub, "map") == 0 ||
        strcmp(sub, "walk") == 0 || strcmp(sub, "tables") == 0 || strcmp(sub, "faults") == 0 ||
        strcmp(sub, "frames") == 0 || strcmp(sub, "check") == 0)
    {
        return pg_dispatch_subcommand(sub, argc - 1, argv + 1);
    }

    console_printf("pg: unknown subcommand '%s'\n", sub);
    pg_print_help();
    return false;
}
