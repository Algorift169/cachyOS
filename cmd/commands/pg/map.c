#include "cmd/commands/pg/common.h"
#include "cmd/commands/pg/pg.h"
#include "console/console.h"
#include "lib/string.h"
#include "mm/paging_inspect.h"

static bool map_print_cb(const paging_mapping_info_t *info, void *ctx)
{
    (void)ctx;
    char size_buf[16];
    char flag_buf[32];
    pg_format_size(info->size, size_buf, sizeof(size_buf));
    pg_format_flags(&info->flags, flag_buf, sizeof(flag_buf));
    console_printf("0x%016llx   0x%016llx   %-8s %s\n", (unsigned long long)info->virt_addr,
                   (unsigned long long)info->phys_addr, size_buf, flag_buf);
    return true;
}

bool pg_cmd_map(int argc, char *argv[])
{
    uint64_t start = 0ULL;
    uint64_t end = 0xFFFFFFFFFFFFFFFFULL;
    uint64_t limit = 32ULL;
    bool have_start = false;
    bool have_end = false;

    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0)
        {
            console_write("Usage: pg map [<start> <end>] [--limit <n>] [--all] [--help]\n");
            console_write("Display active virtual-to-physical mappings.\n");
            return true;
        }
        else if (strcmp(argv[i], "--all") == 0)
        {
            limit = 0ULL;
        }
        else if (strcmp(argv[i], "--limit") == 0)
        {
            if (i + 1 >= argc || !pg_parse_u64(argv[i + 1], &limit))
            {
                console_write("pg map: --limit requires a valid integer\n");
                return false;
            }
            i++;
        }
        else if (!have_start)
        {
            if (!pg_parse_u64(argv[i], &start))
            {
                console_printf("pg map: invalid start address '%s'\n", argv[i]);
                return false;
            }
            have_start = true;
        }
        else if (!have_end)
        {
            if (!pg_parse_u64(argv[i], &end))
            {
                console_printf("pg map: invalid end address '%s'\n", argv[i]);
                return false;
            }
            have_end = true;
        }
        else
        {
            console_printf("pg map: unexpected argument '%s'\n", argv[i]);
            return false;
        }
    }

    if (have_start && have_end && end < start)
    {
        console_write("pg map: end address must be >= start address\n");
        return false;
    }

    console_write("VIRTUAL ADDRESS      PHYSICAL ADDRESS     SIZE     FLAGS\n");
    console_write("------------------------------------------------------------\n");

    bool truncated = false;
    uint64_t shown = paging_enumerate_mappings(start, end, limit, map_print_cb, NULL, &truncated);
    if (truncated)
    {
        console_printf("\nDisplayed %llu entries (truncated; use --limit <n> or --all).\n",
                       (unsigned long long)shown);
    }
    else
    {
        console_printf("\nTotal displayed: %llu entries.\n", (unsigned long long)shown);
    }
    return true;
}
