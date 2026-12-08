#include "cmd/commands/pg/common.h"
#include "cmd/commands/pg/pg.h"
#include "console/console.h"
#include "lib/string.h"
#include "mm/paging_inspect.h"

static const char *status_tag(paging_check_status_t st)
{
    switch (st)
    {
    case PG_CHECK_PASS:
        return "PASS";
    case PG_CHECK_WARNING:
        return "WARNING";
    case PG_CHECK_FAIL:
        return "FAIL";
    default:
        return "NOT CHECKED";
    }
}

bool pg_cmd_check(int argc, char *argv[])
{
    bool verbose = false;
    uint64_t level = 0ULL;

    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0)
        {
            console_write("Usage: pg check [--verbose] [--level <1..5>] [--help]\n");
            console_write("Perform read-only paging integrity diagnostics.\n");
            return true;
        }
        else if (strcmp(argv[i], "--verbose") == 0 || strcmp(argv[i], "-v") == 0)
        {
            verbose = true;
        }
        else if (strcmp(argv[i], "--level") == 0)
        {
            if (i + 1 >= argc || !pg_parse_u64(argv[i + 1], &level))
            {
                console_write("pg check: --level requires a valid integer\n");
                return false;
            }
            i++;
        }
        else
        {
            console_printf("pg check: unknown option '%s'\n", argv[i]);
            return false;
        }
    }

    paging_check_report_t report;
    paging_run_checks((uint8_t)level, &report);

    console_write("\nPAGING INTEGRITY CHECK\n\n");
    for (uint32_t i = 0; i < report.count; i++)
    {
        const paging_check_item_t *it = &report.items[i];
        if (verbose && it->detail)
        {
            console_printf("[%-11s] %s (%s)\n", status_tag(it->status), it->name, it->detail);
        }
        else
        {
            console_printf("[%-11s] %s\n", status_tag(it->status), it->name);
        }
    }
    console_printf("\nRESULT: %s\n", report.overall_pass ? "PASS" : "FAIL");
    return report.overall_pass;
}
