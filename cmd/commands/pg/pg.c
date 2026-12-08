#include "cmd/commands/pg/pg.h"
#include "console/console.h"
#include "lib/string.h"

static void pg_print_help(void) {
    console_write("pg - x86_64 paging inspection and diagnostics\n");
    console_write("Usage: pg <subcommand> [options]\n\n");
    console_write("Subcommands:\n");
    console_write("  status   Display active CPU and paging configuration\n");
    console_write("  stats    Display page-table and mapping statistics\n");
    console_write("  map      Display virtual-to-physical mappings\n");
    console_write("  walk     Perform hardware-format page-table walk\n");
    console_write("  tables   Inspect active page-table hierarchy\n");
    console_write("  faults   Display page-fault diagnostics\n");
    console_write("  frames   Display physical frame allocator statistics\n");
    console_write("  check    Perform read-only paging integrity checks\n");
    console_write("  help     Show this help message\n");
}

bool cmd_pg(int argc, char *argv[]) {
    if (argc < 2 || strcmp(argv[1], "help") == 0 ||
        strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        pg_print_help();
        return true;
    }

    const char *sub = argv[1];
    if (strcmp(sub, "status") == 0) {
        return pg_cmd_status(argc - 1, argv + 1);
    }
    if (strcmp(sub, "stats") == 0) {
        return pg_cmd_stats(argc - 1, argv + 1);
    }
    if (strcmp(sub, "map") == 0) {
        return pg_cmd_map(argc - 1, argv + 1);
    }
    if (strcmp(sub, "walk") == 0) {
        return pg_cmd_walk(argc - 1, argv + 1);
    }
    if (strcmp(sub, "tables") == 0) {
        return pg_cmd_tables(argc - 1, argv + 1);
    }
    if (strcmp(sub, "faults") == 0) {
        return pg_cmd_faults(argc - 1, argv + 1);
    }
    if (strcmp(sub, "frames") == 0) {
        return pg_cmd_frames(argc - 1, argv + 1);
    }
    if (strcmp(sub, "check") == 0) {
        return pg_cmd_check(argc - 1, argv + 1);
    }

    console_printf("pg: unknown subcommand '%s'\n", sub);
    pg_print_help();
    return false;
}
