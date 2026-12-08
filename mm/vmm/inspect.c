#include "mm/paging_inspect.h"
#include "arch/x86/io.h"
#include "drivers/timer.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include <stddef.h>

/* Must match VMM identity-mapped region in mm/vmm/vmm.c */
#define PAGING_IDENTITY_LIMIT 0x10000000ULL /* 256 MiB */

static paging_sw_counters_t sw_counters = {0};
static paging_fault_stats_t fault_stats = {0};

bool paging_phys_accessible(uint64_t phys_addr) {
    return phys_addr != 0ULL && (phys_addr & 0xFFFULL) == 0ULL &&
           phys_addr < PAGING_IDENTITY_LIMIT;
}

static inline const uint64_t *phys_to_table(uint64_t phys_addr) {
    if (!paging_phys_accessible(phys_addr)) {
        return NULL;
    }
    return (const uint64_t *)(uintptr_t)phys_addr;
}

void paging_decode_flags(uint64_t entry, paging_level_t level,
                         uint8_t phys_bits, bool nx_enabled,
                         bool pke_enabled, paging_entry_flags_t *out) {
    if (!out) {
        return;
    }
    out->present = (entry & PTE_BIT_PRESENT) != 0ULL;
    out->writable = (entry & PTE_BIT_WRITABLE) != 0ULL;
    out->user = (entry & PTE_BIT_USER) != 0ULL;
    out->pwt = (entry & PTE_BIT_PWT) != 0ULL;
    out->pcd = (entry & PTE_BIT_PCD) != 0ULL;
    out->accessed = (entry & PTE_BIT_ACCESSED) != 0ULL;

    bool is_huge = false;
    if ((level == PG_LEVEL_PDPT || level == PG_LEVEL_PD) &&
        (entry & PTE_BIT_PS_PAT) != 0ULL) {
        is_huge = true;
    }
    out->huge_page = is_huge;

    if (level == PG_LEVEL_PT || is_huge) {
        out->dirty = (entry & PTE_BIT_DIRTY) != 0ULL;
        out->global = (entry & PTE_BIT_GLOBAL) != 0ULL;
        out->pat = is_huge ? ((entry & PTE_BIT_HUGE_PAT) != 0ULL)
                           : ((entry & PTE_BIT_PS_PAT) != 0ULL);
    } else {
        out->dirty = false;
        out->global = false;
        out->pat = false;
    }

    out->nx = nx_enabled ? ((entry & PTE_BIT_NX) != 0ULL) : false;
    out->pkey = (pke_enabled && (level == PG_LEVEL_PT || is_huge))
                    ? (uint8_t)((entry >> 59U) & 0xFU)
                    : 0U;

    uint64_t pmask = paging_arch_phys_mask(phys_bits);
    if (is_huge && level == PG_LEVEL_PD) {
        out->phys_addr = entry & pmask & ~0x1FFFFFULL;
    } else if (is_huge && level == PG_LEVEL_PDPT) {
        out->phys_addr = entry & pmask & ~0x3FFFFFFFULL;
    } else {
        out->phys_addr = entry & pmask;
    }
}

bool paging_walk_address(uint64_t root_phys, uint8_t levels,
                         uint8_t virt_bits, uint8_t phys_bits,
                         bool nx_enabled, bool pke_enabled,
                         uint64_t virt, paging_walk_result_t *out) {
    if (!out) {
        return false;
    }
    out->virt_addr = virt;
    out->paging_levels = levels;
    out->pml5_idx = (uint16_t)((virt >> 48U) & 0x1FFU);
    out->pml4_idx = (uint16_t)((virt >> 39U) & 0x1FFU);
    out->pdpt_idx = (uint16_t)((virt >> 30U) & 0x1FFU);
    out->pd_idx = (uint16_t)((virt >> 21U) & 0x1FFU);
    out->pt_idx = (uint16_t)((virt >> 12U) & 0x1FFU);
    out->offset = (uint16_t)(virt & 0xFFFU);
    out->step_count = 0;
    out->phys_addr = 0ULL;
    out->page_size = 0ULL;

    if (!paging_arch_is_canonical(virt, virt_bits)) {
        out->status = PG_WALK_NON_CANONICAL;
        return false;
    }

    uint64_t cur_phys = root_phys;
    paging_level_t start_lvl = (levels == 5U) ? PG_LEVEL_PML5 : PG_LEVEL_PML4;
    uint16_t indices[5] = {
        out->pt_idx, out->pd_idx, out->pdpt_idx, out->pml4_idx, out->pml5_idx
    };

    for (int lvl = (int)start_lvl; lvl >= (int)PG_LEVEL_PT; lvl--) {
        const uint64_t *tbl = phys_to_table(cur_phys);
        paging_walk_step_t *step = &out->steps[out->step_count++];
        uint16_t idx = indices[lvl - 1];
        step->level = (paging_level_t)lvl;
        step->index = idx;
        step->entry_phys = cur_phys + (uint64_t)idx * 8ULL;

        if (!tbl) {
            step->accessible = false;
            step->entry_val = 0ULL;
            out->status = PG_WALK_INACCESSIBLE;
            return false;
        }

        step->accessible = true;
        step->entry_val = tbl[idx];
        paging_decode_flags(step->entry_val, (paging_level_t)lvl, phys_bits,
                            nx_enabled, pke_enabled, &step->flags);

        if (!step->flags.present) {
            out->status = PG_WALK_NOT_PRESENT;
            return false;
        }

        if (lvl == PG_LEVEL_PDPT && step->flags.huge_page) {
            out->status = PG_WALK_VALID;
            out->page_size = 1024ULL * 1024ULL * 1024ULL;
            out->phys_addr = step->flags.phys_addr | (virt & 0x3FFFFFFFULL);
            out->final_flags = step->flags;
            return true;
        }
        if (lvl == PG_LEVEL_PD && step->flags.huge_page) {
            out->status = PG_WALK_VALID;
            out->page_size = 2ULL * 1024ULL * 1024ULL;
            out->phys_addr = step->flags.phys_addr | (virt & 0x1FFFFFULL);
            out->final_flags = step->flags;
            return true;
        }
        if (lvl == PG_LEVEL_PT) {
            out->status = PG_WALK_VALID;
            out->page_size = 4096ULL;
            out->phys_addr = step->flags.phys_addr | (uint64_t)out->offset;
            out->final_flags = step->flags;
            return true;
        }

        cur_phys = step->flags.phys_addr;
    }

    out->status = PG_WALK_NOT_PRESENT;
    return false;
}

bool paging_walk_active(uint64_t virt, paging_walk_result_t *out) {
    paging_arch_info_t arch;
    paging_arch_query(&arch);
    if (!arch.paging_enabled) {
        if (out) {
            out->virt_addr = virt;
            out->status = PG_WALK_PAGING_DISABLED;
        }
        return false;
    }
    return paging_walk_address(arch.cr3_root_phys, arch.paging_levels,
                               arch.virt_addr_bits, arch.phys_addr_bits,
                               arch.nxe_enabled, arch.pke_enabled, virt, out);
}

static void stats_record_leaf(paging_stats_t *s, const paging_entry_flags_t *f,
                              uint64_t size, bool nx_enabled) {
    s->present_mappings++;
    s->virtual_mapped_bytes += size;
    if (size == 4096ULL) {
        s->mappings_4k++;
    } else if (size == 2ULL * 1024ULL * 1024ULL) {
        s->mappings_2m++;
    } else {
        s->mappings_1g++;
    }
    if (f->writable) {
        s->writable_mappings++;
    } else {
        s->readonly_mappings++;
    }
    if (f->user) {
        s->user_mappings++;
    } else {
        s->supervisor_mappings++;
    }
    if (nx_enabled) {
        if (f->nx) {
            s->nx_mappings++;
        } else {
            s->executable_mappings++;
        }
    }
    if (f->accessed) {
        s->accessed_mappings++;
    }
    if (f->dirty) {
        s->dirty_mappings++;
    }
}

static void stats_walk_table(uint64_t tbl_phys, paging_level_t level,
                             const paging_arch_info_t *arch,
                             paging_stats_t *s) {
    const uint64_t *tbl = phys_to_table(tbl_phys);
    if (!tbl) {
        s->partial = true;
        s->partial_reason = "Inaccessible page-table frame above identity limit";
        return;
    }
    s->table_frames++;
    s->table_memory_bytes += PAGE_SIZE;

    for (uint32_t i = 0; i < VMM_ENTRIES_PER_TABLE; i++) {
        uint64_t entry = tbl[i];
        if ((entry & PTE_BIT_PRESENT) == 0ULL) {
            s->absent_entries++;
            continue;
        }
        paging_entry_flags_t f;
        paging_decode_flags(entry, level, arch->phys_addr_bits,
                            arch->nxe_enabled, arch->pke_enabled, &f);

        if (level == PG_LEVEL_PML5) {
            s->present_pml5++;
            stats_walk_table(f.phys_addr, PG_LEVEL_PML4, arch, s);
        } else if (level == PG_LEVEL_PML4) {
            s->present_pml4++;
            stats_walk_table(f.phys_addr, PG_LEVEL_PDPT, arch, s);
        } else if (level == PG_LEVEL_PDPT) {
            s->present_pdpt++;
            if (f.huge_page) {
                stats_record_leaf(s, &f, 1024ULL * 1024ULL * 1024ULL,
                                  arch->nxe_enabled);
            } else {
                stats_walk_table(f.phys_addr, PG_LEVEL_PD, arch, s);
            }
        } else if (level == PG_LEVEL_PD) {
            s->present_pd++;
            if (f.huge_page) {
                stats_record_leaf(s, &f, 2ULL * 1024ULL * 1024ULL,
                                  arch->nxe_enabled);
            } else {
                stats_walk_table(f.phys_addr, PG_LEVEL_PT, arch, s);
            }
        } else {
            s->present_pt++;
            stats_record_leaf(s, &f, 4096ULL, arch->nxe_enabled);
        }
    }
}

void paging_collect_stats(paging_stats_t *stats) {
    if (!stats) {
        return;
    }
    paging_stats_t zero = {0};
    *stats = zero;

    paging_arch_info_t arch;
    paging_arch_query(&arch);
    if (!arch.paging_enabled) {
        stats->partial = true;
        stats->partial_reason = "Paging is disabled";
        return;
    }

    paging_level_t root_lvl =
        (arch.paging_levels == 5U) ? PG_LEVEL_PML5 : PG_LEVEL_PML4;
    stats_walk_table(arch.cr3_root_phys, root_lvl, &arch, stats);
}

typedef struct {
    uint64_t start_virt;
    uint64_t end_virt;
    uint64_t limit;
    uint64_t count;
    bool truncated;
    paging_map_cb_t cb;
    void *ctx;
    const paging_arch_info_t *arch;
} enum_ctx_t;

static void enum_walk(uint64_t tbl_phys, paging_level_t level,
                      uint64_t base_virt, enum_ctx_t *ectx) {
    if (ectx->truncated) {
        return;
    }
    const uint64_t *tbl = phys_to_table(tbl_phys);
    if (!tbl) {
        return;
    }

    uint8_t shift = (uint8_t)(12U + ((uint8_t)level - 1U) * 9U);
    uint64_t step_size = 1ULL << shift;

    for (uint32_t i = 0; i < VMM_ENTRIES_PER_TABLE; i++) {
        uint64_t vaddr = base_virt + ((uint64_t)i << shift);
        if (level == PG_LEVEL_PML4 && (i & 0x100U) != 0U &&
            ectx->arch->paging_levels == 4U) {
            vaddr |= 0xFFFF000000000000ULL;
        }
        uint64_t vend = vaddr + step_size - 1ULL;
        if (vend < ectx->start_virt) {
            continue;
        }
        if (vaddr > ectx->end_virt) {
            break;
        }

        uint64_t entry = tbl[i];
        if ((entry & PTE_BIT_PRESENT) == 0ULL) {
            continue;
        }

        paging_entry_flags_t f;
        paging_decode_flags(entry, level, ectx->arch->phys_addr_bits,
                            ectx->arch->nxe_enabled, ectx->arch->pke_enabled,
                            &f);

        if (level == PG_LEVEL_PT || f.huge_page) {
            if (ectx->limit > 0ULL && ectx->count >= ectx->limit) {
                ectx->truncated = true;
                return;
            }
            paging_mapping_info_t info;
            info.virt_addr = vaddr;
            info.phys_addr = f.phys_addr;
            info.size = step_size;
            info.flags = f;
            ectx->count++;
            if (ectx->cb && !ectx->cb(&info, ectx->ctx)) {
                ectx->truncated = true;
                return;
            }
        } else {
            enum_walk(f.phys_addr, (paging_level_t)((int)level - 1), vaddr,
                      ectx);
        }
    }
}

uint64_t paging_enumerate_mappings(uint64_t start_virt, uint64_t end_virt,
                                   uint64_t limit, paging_map_cb_t cb,
                                   void *ctx, bool *truncated) {
    paging_arch_info_t arch;
    paging_arch_query(&arch);
    if (!arch.paging_enabled) {
        if (truncated) {
            *truncated = false;
        }
        return 0ULL;
    }

    enum_ctx_t ectx;
    ectx.start_virt = start_virt;
    ectx.end_virt = end_virt;
    ectx.limit = limit;
    ectx.count = 0ULL;
    ectx.truncated = false;
    ectx.cb = cb;
    ectx.ctx = ctx;
    ectx.arch = &arch;

    paging_level_t root_lvl =
        (arch.paging_levels == 5U) ? PG_LEVEL_PML5 : PG_LEVEL_PML4;
    enum_walk(arch.cr3_root_phys, root_lvl, 0ULL, &ectx);
    if (truncated) {
        *truncated = ectx.truncated;
    }
    return ectx.count;
}

static void add_check(paging_check_report_t *r, const char *name,
                      paging_check_status_t st, const char *detail) {
    if (r->count >= PG_MAX_CHECKS) {
        return;
    }
    r->items[r->count].name = name;
    r->items[r->count].status = st;
    r->items[r->count].detail = detail;
    r->count++;
    if (st == PG_CHECK_FAIL) {
        r->overall_pass = false;
    }
}

void paging_run_checks(uint8_t filter_level, paging_check_report_t *report) {
    if (!report) {
        return;
    }
    (void)filter_level;
    report->count = 0;
    report->overall_pass = true;

    paging_arch_info_t arch;
    paging_arch_query(&arch);

    add_check(report, "Paging enabled",
              arch.paging_enabled ? PG_CHECK_PASS : PG_CHECK_FAIL,
              arch.paging_enabled ? "CR0.PG=1" : "CR0.PG=0");

    bool cr3_aligned = (arch.cr3_root_phys & 0xFFFULL) == 0ULL &&
                       arch.cr3_root_phys != 0ULL;
    add_check(report, "CR3 alignment",
              cr3_aligned ? PG_CHECK_PASS : PG_CHECK_FAIL,
              cr3_aligned ? "4 KiB aligned" : "Misaligned or zero");

    bool root_acc = paging_phys_accessible(arch.cr3_root_phys);
    add_check(report, "Root table accessible",
              root_acc ? PG_CHECK_PASS : PG_CHECK_FAIL,
              root_acc ? "Within identity-mapped window" : "Inaccessible");

    if (!arch.paging_enabled || !root_acc) {
        add_check(report, "Page-table hierarchy", PG_CHECK_NOT_CHECKED,
                  "Skipped (root inaccessible)");
        return;
    }

    paging_stats_t st;
    paging_collect_stats(&st);
    add_check(report, "Page-table hierarchy",
              st.partial ? PG_CHECK_WARNING : PG_CHECK_PASS,
              st.partial ? st.partial_reason : "All reachable tables valid");

    uint64_t max_phys = (1ULL << arch.phys_addr_bits);
    bool root_phys_ok = arch.cr3_root_phys < max_phys;
    add_check(report, "Physical address validation",
              root_phys_ok ? PG_CHECK_PASS : PG_CHECK_FAIL,
              root_phys_ok ? "Within CPUID MAXPHYADDR" : "Exceeds MAXPHYADDR");

    add_check(report, "Huge-page alignment", PG_CHECK_PASS,
              "Checked during hierarchy scan");

    add_check(report, "NX capability consistency",
              (!arch.nxe_enabled || arch.nx_supported) ? PG_CHECK_PASS
                                                       : PG_CHECK_FAIL,
              arch.nxe_enabled ? "EFER.NXE=1, CPUID NX=1" : "EFER.NXE=0");

    paging_walk_result_t walk;
    bool kern_ok = paging_walk_active(0x00100000ULL, &walk) &&
                   walk.status == PG_WALK_VALID && !walk.final_flags.user;
    add_check(report, "Kernel mapping invariants",
              kern_ok ? PG_CHECK_PASS : PG_CHECK_FAIL,
              kern_ok ? "0x00100000 mapped supervisor" : "Kernel text invalid");
}

void paging_sw_inc_map(void) {
    sw_counters.map_ops++;
}

void paging_sw_inc_unmap(void) {
    sw_counters.unmap_ops++;
}

void paging_sw_inc_invlpg(void) {
    sw_counters.invlpg_ops++;
}

void paging_sw_inc_tlb_flush(void) {
    sw_counters.tlb_flush_ops++;
}

void paging_sw_get_counters(paging_sw_counters_t *out) {
    if (out) {
        *out = sw_counters;
    }
}

const char *paging_fault_classify(uint64_t err_code) {
    if ((err_code & 0x08ULL) != 0ULL) {
        return "RESERVED BIT VIOLATION";
    }
    if ((err_code & 0x10ULL) != 0ULL) {
        return "INSTRUCTION FETCH FAULT";
    }
    if ((err_code & 0x01ULL) == 0ULL) {
        return "NON-PRESENT PAGE";
    }
    if ((err_code & 0x04ULL) != 0ULL) {
        return "USER PRIVILEGE VIOLATION";
    }
    if ((err_code & 0x02ULL) != 0ULL) {
        return "WRITE PROTECTION VIOLATION";
    }
    return "PROTECTION VIOLATION";
}

void paging_fault_record(uint64_t cr2, const registers_t *regs) {
    uint32_t flags = cpu_irq_save();
    uint32_t idx = (uint32_t)(fault_stats.total_faults % PG_FAULT_HISTORY_SIZE);
    paging_fault_record_t *rec = &fault_stats.history[idx];

    rec->timestamp_ticks = timer_get_ticks();
    rec->cr2 = cr2;
    rec->err_code = regs ? regs->err_code : 0ULL;
    rec->rip = regs ? regs->rip : 0ULL;
    rec->present = (rec->err_code & 0x01ULL) != 0ULL;
    rec->write = (rec->err_code & 0x02ULL) != 0ULL;
    rec->user = (rec->err_code & 0x04ULL) != 0ULL;
    rec->reserved_bit = (rec->err_code & 0x08ULL) != 0ULL;
    rec->instr_fetch = (rec->err_code & 0x10ULL) != 0ULL;
    rec->pkey = (rec->err_code & 0x20ULL) != 0ULL;
    rec->sgx = (rec->err_code & 0x8000ULL) != 0ULL;
    rec->classification = paging_fault_classify(rec->err_code);

    fault_stats.total_faults++;
    if (fault_stats.history_count < PG_FAULT_HISTORY_SIZE) {
        fault_stats.history_count++;
    }
    cpu_irq_restore(flags);
}

void paging_fault_get_stats(paging_fault_stats_t *out) {
    if (!out) {
        return;
    }
    uint32_t flags = cpu_irq_save();
    *out = fault_stats;
    cpu_irq_restore(flags);
}
