#include "cmd/commands/pg/pg.h"
#include "console/console.h"
#include "lib/string.h"
#include "mm/paging_inspect.h"

bool pg_cmd_faults(int argc, char *argv[]) {
    bool show_history = false;
    bool count_only = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            console_write("Usage: pg faults [--history] [--count] [--help]\n");
            console_write("Display page-fault diagnostics.\n");
            return true;
        } else if (strcmp(argv[i], "--history") == 0) {
            show_history = true;
        } else if (strcmp(argv[i], "--count") == 0) {
            count_only = true;
        } else {
            console_printf("pg faults: unknown option '%s'\n", argv[i]);
            return false;
        }
    }

    paging_fault_stats_t fs;
    paging_fault_get_stats(&fs);

    if (count_only) {
        console_printf("Total Page Faults: %llu\n",
                       (unsigned long long)fs.total_faults);
        return true;
    }

    console_write("\nPAGE FAULT DIAGNOSTICS\n\n");
    console_printf("Total Faults       : %llu\n",
                   (unsigned long long)fs.total_faults);

    if (fs.total_faults == 0ULL) {
        console_write("No page faults recorded since boot.\n");
        return true;
    }

    uint32_t last_idx =
        (uint32_t)((fs.total_faults - 1ULL) % PG_FAULT_HISTORY_SIZE);
    const paging_fault_record_t *last = &fs.history[last_idx];

    console_printf("Last Fault Address : 0x%016llx\n",
                   (unsigned long long)last->cr2);
    console_printf("Faulting RIP       : 0x%016llx\n",
                   (unsigned long long)last->rip);
    console_printf("Error Code         : 0x%08llx\n\n",
                   (unsigned long long)last->err_code);
    console_printf("Present            : %s\n", last->present ? "YES" : "NO");
    console_printf("Access Type        : %s\n",
                   last->write ? "WRITE" : "READ");
    console_printf("Privilege          : %s\n",
                   last->user ? "USER" : "SUPERVISOR");
    console_printf("Reserved Bit       : %s\n",
                   last->reserved_bit ? "YES" : "NO");
    console_printf("Instruction Fetch  : %s\n",
                   last->instr_fetch ? "YES" : "NO");
    console_printf("Classification     : %s\n",
                   last->classification ? last->classification : "UNKNOWN");

    if (show_history) {
        console_write("\nFAULT HISTORY:\n");
        for (uint32_t i = 0; i < fs.history_count; i++) {
            const paging_fault_record_t *r = &fs.history[i];
            console_printf("  [%u] tick=%llu CR2=0x%016llx RIP=0x%016llx err=0x%llx (%s)\n",
                           i, (unsigned long long)r->timestamp_ticks,
                           (unsigned long long)r->cr2,
                           (unsigned long long)r->rip,
                           (unsigned long long)r->err_code,
                           r->classification ? r->classification : "UNKNOWN");
        }
    }
    return true;
}
