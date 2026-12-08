#include "cmd/commands/pg/common.h"
#include "cmd/commands/pg/pg.h"
#include "console/console.h"
#include "lib/string.h"
#include "mm/paging_inspect.h"

bool pg_cmd_walk(int argc, char *argv[])
{
    bool verbose = false;
    uint64_t vaddr = 0ULL;
    bool have_addr = false;

    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0)
        {
            console_write("Usage: pg walk [--verbose] <virtual_address>\n");
            console_write("Perform a hardware-format page-table walk.\n");
            return true;
        }
        else if (strcmp(argv[i], "--verbose") == 0 || strcmp(argv[i], "-v") == 0)
        {
            verbose = true;
        }
        else if (!have_addr)
        {
            if (!pg_parse_u64(argv[i], &vaddr))
            {
                console_printf("pg walk: invalid virtual address '%s'\n", argv[i]);
                return false;
            }
            have_addr = true;
        }
        else
        {
            console_printf("pg walk: unexpected argument '%s'\n", argv[i]);
            return false;
        }
    }

    if (!have_addr)
    {
        console_write("pg walk: virtual address required\n");
        return false;
    }

    paging_walk_result_t r;
    paging_walk_active(vaddr, &r);

    console_write("\nVIRTUAL ADDRESS TRANSLATION\n\n");
    console_printf("Virtual Address : 0x%016llx\n", (unsigned long long)r.virt_addr);
    if (r.status == PG_WALK_PAGING_DISABLED)
    {
        console_write("RESULT\nMapping Status  : PAGING DISABLED\n");
        return true;
    }
    if (r.status == PG_WALK_NON_CANONICAL)
    {
        console_write("RESULT\nMapping Status  : NON-CANONICAL ADDRESS\n");
        return true;
    }

    console_printf("Paging Mode     : %u-Level\n", r.paging_levels);
    if (r.paging_levels == 5U)
    {
        console_printf("PML5 INDEX      : %u\n", r.pml5_idx);
    }
    console_printf("PML4 INDEX      : %u\n", r.pml4_idx);
    console_printf("PDPT INDEX      : %u\n", r.pdpt_idx);
    console_printf("PD INDEX        : %u\n", r.pd_idx);
    console_printf("PT INDEX        : %u\n", r.pt_idx);
    console_printf("PAGE OFFSET     : 0x%03x\n\n", r.offset);

    if (verbose)
    {
        for (uint8_t i = 0; i < r.step_count; i++)
        {
            const paging_walk_step_t *st = &r.steps[i];
            char fbuf[32];
            pg_format_flags(&st->flags, fbuf, sizeof(fbuf));
            console_printf("  [%s idx=%u] entry@0x%016llx val=0x%016llx (%s)\n",
                           pg_level_name(st->level), st->index, (unsigned long long)st->entry_phys,
                           (unsigned long long)st->entry_val,
                           st->accessible ? fbuf : "INACCESSIBLE");
        }
        console_write("\n");
    }

    console_write("RESULT\n");
    if (r.status == PG_WALK_VALID)
    {
        char sbuf[16];
        char fbuf[32];
        pg_format_size(r.page_size, sbuf, sizeof(sbuf));
        pg_format_flags(&r.final_flags, fbuf, sizeof(fbuf));
        console_write("Mapping Status  : VALID\n");
        console_printf("Physical Address: 0x%016llx\n", (unsigned long long)r.phys_addr);
        console_printf("Page Size       : %s\n", sbuf);
        console_printf("Permissions     : %s\n", fbuf);
    }
    else if (r.status == PG_WALK_INACCESSIBLE)
    {
        console_write("Mapping Status  : INACCESSIBLE TABLE\n");
    }
    else
    {
        console_write("Mapping Status  : NOT PRESENT\n");
    }
    return true;
}
