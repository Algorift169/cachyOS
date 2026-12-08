#include "cmd/commands/pg/common.h"
#include "cmd/commands/pg/pg.h"
#include "console/console.h"
#include "lib/string.h"
#include "mm/paging_inspect.h"
#include "mm/vmm.h"

static void dump_table(uint64_t tbl_phys, paging_level_t level,
                       const paging_arch_info_t *arch, bool verbose,
                       uint8_t filter_level) {
    if (!paging_phys_accessible(tbl_phys)) {
        console_printf("  [INACCESSIBLE TABLE @ 0x%016llx]\n",
                       (unsigned long long)tbl_phys);
        return;
    }

    const uint64_t *tbl = (const uint64_t *)(uintptr_t)tbl_phys;
    bool show_this = (filter_level == 0U || filter_level == (uint8_t)level);

    if (show_this) {
        console_printf("\n%s @ 0x%016llx\n", pg_level_name(level),
                       (unsigned long long)tbl_phys);
        console_write("INDEX   ENTRY ADDRESS      PRESENT   CHILD / TARGET\n");
        console_write("----------------------------------------------------------\n");
    }

    uint32_t shown = 0;
    for (uint32_t i = 0; i < VMM_ENTRIES_PER_TABLE; i++) {
        uint64_t entry = tbl[i];
        bool present = (entry & PTE_BIT_PRESENT) != 0ULL;
        if (!present && !verbose) {
            continue;
        }
        paging_entry_flags_t f;
        paging_decode_flags(entry, level, arch->phys_addr_bits,
                            arch->nxe_enabled, arch->pke_enabled, &f);

        if (show_this && (verbose || shown < 16U)) {
            if (present) {
                console_printf("%03u     0x%016llx YES       0x%016llx%s\n",
                               i, (unsigned long long)(tbl_phys + i * 8ULL),
                               (unsigned long long)f.phys_addr,
                               f.huge_page ? " (HUGE)" : "");
            } else {
                console_printf("%03u     0x%016llx NO        N/A\n", i,
                               (unsigned long long)(tbl_phys + i * 8ULL));
            }
            shown++;
        }

        if (present && !f.huge_page && level > PG_LEVEL_PT &&
            (filter_level == 0U || filter_level < (uint8_t)level)) {
            if (verbose || i < 4U) {
                dump_table(f.phys_addr, (paging_level_t)((int)level - 1), arch,
                           verbose, filter_level);
            }
        }
    }
}

bool pg_cmd_tables(int argc, char *argv[]) {
    bool verbose = false;
    uint64_t level_arg = 0ULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            console_write("Usage: pg tables [--level <1..5>] [--verbose] [--help]\n");
            console_write("Inspect the active page-table hierarchy.\n");
            return true;
        } else if (strcmp(argv[i], "--verbose") == 0 ||
                   strcmp(argv[i], "-v") == 0) {
            verbose = true;
        } else if (strcmp(argv[i], "--level") == 0) {
            if (i + 1 >= argc || !pg_parse_u64(argv[i + 1], &level_arg) ||
                level_arg < 1ULL || level_arg > 5ULL) {
                console_write("pg tables: --level requires 1..5\n");
                return false;
            }
            i++;
        } else {
            console_printf("pg tables: unknown option '%s'\n", argv[i]);
            return false;
        }
    }

    paging_arch_info_t arch;
    paging_arch_query(&arch);
    if (!arch.paging_enabled) {
        console_write("Paging is disabled.\n");
        return true;
    }

    paging_level_t root_lvl =
        (arch.paging_levels == 5U) ? PG_LEVEL_PML5 : PG_LEVEL_PML4;

    console_write("\nPAGE TABLE HIERARCHY\n");
    console_printf("ROOT: %s (%u-Level)\n", pg_level_name(root_lvl),
                   arch.paging_levels);
    console_printf("Physical Address: 0x%016llx\n",
                   (unsigned long long)arch.cr3_root_phys);

    dump_table(arch.cr3_root_phys, root_lvl, &arch, verbose,
               (uint8_t)level_arg);
    return true;
}
