#include "cmd/commands/pg/common.h"
#include "cmd/commands/pg/pg.h"
#include "console/console.h"
#include "lib/string.h"
#include "mm/paging_inspect.h"

bool pg_cmd_stats(int argc, char *argv[]) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            console_write("Usage: pg stats [--help]\n");
            console_write("Display page-table, mapping, and TLB operation statistics.\n");
            return true;
        }
        console_printf("pg stats: unknown option '%s'\n", argv[i]);
        return false;
    }

    paging_stats_t s;
    paging_collect_stats(&s);

    paging_sw_counters_t sw;
    paging_sw_get_counters(&sw);

    paging_arch_info_t arch;
    paging_arch_query(&arch);

    char vmem_buf[32];
    char tmem_buf[32];
    pg_format_size(s.virtual_mapped_bytes, vmem_buf, sizeof(vmem_buf));
    pg_format_size(s.table_memory_bytes, tmem_buf, sizeof(tmem_buf));

    console_write("\nPAGING STATISTICS\n\n");
    if (s.partial) {
        console_printf("Status                : PARTIAL (%s)\n\n",
                       s.partial_reason ? s.partial_reason : "unknown");
    }
    console_printf("Present Mappings      : %llu\n",
                   (unsigned long long)s.present_mappings);
    console_printf("Absent Entries        : %llu\n",
                   (unsigned long long)s.absent_entries);
    console_printf("  4 KiB Mappings      : %llu\n",
                   (unsigned long long)s.mappings_4k);
    console_printf("  2 MiB Mappings      : %llu\n",
                   (unsigned long long)s.mappings_2m);
    console_printf("  1 GiB Mappings      : %llu\n\n",
                   (unsigned long long)s.mappings_1g);

    console_printf("Present PML5 Entries  : %llu\n",
                   (unsigned long long)s.present_pml5);
    console_printf("Present PML4 Entries  : %llu\n",
                   (unsigned long long)s.present_pml4);
    console_printf("Present PDPT Entries  : %llu\n",
                   (unsigned long long)s.present_pdpt);
    console_printf("Present PD Entries    : %llu\n",
                   (unsigned long long)s.present_pd);
    console_printf("Present PT Entries    : %llu\n\n",
                   (unsigned long long)s.present_pt);

    console_printf("Writable Mappings     : %llu\n",
                   (unsigned long long)s.writable_mappings);
    console_printf("Read-Only Mappings    : %llu\n",
                   (unsigned long long)s.readonly_mappings);
    console_printf("User Mappings         : %llu\n",
                   (unsigned long long)s.user_mappings);
    console_printf("Supervisor Mappings   : %llu\n",
                   (unsigned long long)s.supervisor_mappings);
    if (arch.nxe_enabled) {
        console_printf("Executable Mappings   : %llu\n",
                       (unsigned long long)s.executable_mappings);
        console_printf("NX Mappings           : %llu\n",
                       (unsigned long long)s.nx_mappings);
    } else {
        console_write("NX/Exec Mappings      : N/A (EFER.NXE=0)\n");
    }
    console_printf("Accessed Mappings     : %llu\n",
                   (unsigned long long)s.accessed_mappings);
    console_printf("Dirty Mappings        : %llu\n\n",
                   (unsigned long long)s.dirty_mappings);

    console_printf("Virtual Mapped Memory : %llu bytes (%s)\n",
                   (unsigned long long)s.virtual_mapped_bytes, vmem_buf);
    console_printf("Page-Table Frames     : %llu\n",
                   (unsigned long long)s.table_frames);
    console_printf("Page-Table Memory     : %llu bytes (%s)\n\n",
                   (unsigned long long)s.table_memory_bytes, tmem_buf);

    console_write("Software Counters:\n");
    console_printf("  Map Operations      : %llu\n",
                   (unsigned long long)sw.map_ops);
    console_printf("  Unmap Operations    : %llu\n",
                   (unsigned long long)sw.unmap_ops);
    console_printf("  INVLPG Calls        : %llu\n",
                   (unsigned long long)sw.invlpg_ops);
    console_printf("  TLB Flushes         : %llu\n",
                   (unsigned long long)sw.tlb_flush_ops);
    return true;
}
