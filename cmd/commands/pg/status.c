#include "arch/x86/mm/paging_arch.h"
#include "cmd/commands/pg/pg.h"
#include "console/console.h"
#include "lib/string.h"
#include "mm/paging_inspect.h"

bool pg_cmd_status(int argc, char *argv[]) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            console_write("Usage: pg status [--help]\n");
            console_write("Display active CPU and paging configuration.\n");
            return true;
        }
        console_printf("pg status: unknown option '%s'\n", argv[i]);
        return false;
    }

    paging_arch_info_t info;
    paging_arch_query(&info);

    console_write("\nCACHYOS PAGING STATUS\n\n");
    console_write("Architecture          : x86_64\n");
    console_printf("Paging                : %s\n",
                   info.paging_enabled ? "ENABLED" : "DISABLED");
    console_printf("Paging Mode           : %u-Level\n", info.paging_levels);
    console_printf("Paging Levels         : %u\n\n", info.paging_levels);

    console_printf("Virtual Address Width : %u-bit\n", info.virt_addr_bits);
    console_printf("Physical Address Width: %u-bit\n\n", info.phys_addr_bits);

    console_write("Base Page Size        : 4 KiB\n");
    console_printf("Huge Pages            : %s%s\n\n",
                   info.huge_2m_supported ? "2 MiB" : "",
                   info.huge_1g_supported ? ", 1 GiB (supported)"
                                          : " (2 MiB supported)");

    console_printf("CR0.PG                : %u\n", info.paging_enabled ? 1U : 0U);
    console_printf("CR0.WP                : %u\n", info.wp_enabled ? 1U : 0U);
    console_printf("CR3 (raw)             : 0x%016llx\n",
                   (unsigned long long)info.cr3);
    console_printf("CR3 (root phys)       : 0x%016llx\n",
                   (unsigned long long)info.cr3_root_phys);
    console_printf("CR4.PSE               : %u\n", info.pse_enabled ? 1U : 0U);
    console_printf("CR4.PGE               : %u (%s)\n",
                   info.pge_enabled ? 1U : 0U,
                   info.pge_supported ? "supported" : "unsupported");
    console_printf("CR4.PCIDE             : %u (%s)\n",
                   info.pcide_enabled ? 1U : 0U,
                   info.pcid_supported ? "supported" : "unsupported");
    console_printf("CR4.LA57              : %u (%s)\n",
                   info.la57_enabled ? 1U : 0U,
                   info.la57_supported ? "supported" : "unsupported");
    if (info.smep_supported) {
        console_printf("CR4.SMEP              : %u\n",
                       info.smep_enabled ? 1U : 0U);
    } else {
        console_write("CR4.SMEP              : UNSUPPORTED\n");
    }
    if (info.smap_supported) {
        console_printf("CR4.SMAP              : %u\n",
                       info.smap_enabled ? 1U : 0U);
    } else {
        console_write("CR4.SMAP              : UNSUPPORTED\n");
    }
    console_printf("EFER.NXE              : %u (%s)\n",
                   info.nxe_enabled ? 1U : 0U,
                   info.nx_supported ? "NX supported" : "NX unsupported");
    console_printf("Root Table Status     : %s\n",
                   paging_phys_accessible(info.cr3_root_phys) ? "ACCESSIBLE"
                                                              : "INACCESSIBLE");
    return true;
}
