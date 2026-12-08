#ifndef MM_PAGING_INSPECT_H
#define MM_PAGING_INSPECT_H

#include "arch/x86/isr.h"
#include "arch/x86/mm/paging_arch.h"
#include <stdbool.h>
#include <stdint.h>

/* Page-table entry bit definitions */
#define PTE_BIT_PRESENT   (1ULL << 0)
#define PTE_BIT_WRITABLE  (1ULL << 1)
#define PTE_BIT_USER      (1ULL << 2)
#define PTE_BIT_PWT       (1ULL << 3)
#define PTE_BIT_PCD       (1ULL << 4)
#define PTE_BIT_ACCESSED  (1ULL << 5)
#define PTE_BIT_DIRTY     (1ULL << 6)
#define PTE_BIT_PS_PAT    (1ULL << 7)  /* PS in PDE/PDPTE; PAT in PTE */
#define PTE_BIT_GLOBAL    (1ULL << 8)
#define PTE_BIT_HUGE_PAT  (1ULL << 12) /* PAT in 2M/1G huge-page entries */
#define PTE_BIT_NX        (1ULL << 63)

typedef enum {
    PG_LEVEL_PML5 = 5,
    PG_LEVEL_PML4 = 4,
    PG_LEVEL_PDPT = 3,
    PG_LEVEL_PD   = 2,
    PG_LEVEL_PT   = 1
} paging_level_t;

typedef struct {
    bool present;
    bool writable;
    bool user;
    bool pwt;
    bool pcd;
    bool accessed;
    bool dirty;
    bool huge_page;
    bool pat;
    bool global;
    bool nx;
    uint8_t pkey;
    uint64_t phys_addr;
} paging_entry_flags_t;

typedef struct {
    paging_level_t level;
    uint16_t index;
    uint64_t entry_phys;
    uint64_t entry_val;
    paging_entry_flags_t flags;
    bool accessible;
} paging_walk_step_t;

typedef enum {
    PG_WALK_VALID = 0,
    PG_WALK_NON_CANONICAL,
    PG_WALK_NOT_PRESENT,
    PG_WALK_INACCESSIBLE,
    PG_WALK_PAGING_DISABLED
} paging_walk_status_t;

typedef struct {
    uint64_t virt_addr;
    uint8_t paging_levels;
    uint16_t pml5_idx;
    uint16_t pml4_idx;
    uint16_t pdpt_idx;
    uint16_t pd_idx;
    uint16_t pt_idx;
    uint16_t offset;

    paging_walk_step_t steps[5];
    uint8_t step_count;

    paging_walk_status_t status;
    uint64_t phys_addr;
    uint64_t page_size;
    paging_entry_flags_t final_flags;
} paging_walk_result_t;

typedef struct {
    uint64_t present_mappings;
    uint64_t absent_entries;
    uint64_t mappings_4k;
    uint64_t mappings_2m;
    uint64_t mappings_1g;

    uint64_t present_pml5;
    uint64_t present_pml4;
    uint64_t present_pdpt;
    uint64_t present_pd;
    uint64_t present_pt;

    uint64_t table_frames;
    uint64_t writable_mappings;
    uint64_t readonly_mappings;
    uint64_t user_mappings;
    uint64_t supervisor_mappings;
    uint64_t executable_mappings;
    uint64_t nx_mappings;
    uint64_t accessed_mappings;
    uint64_t dirty_mappings;

    uint64_t virtual_mapped_bytes;
    uint64_t table_memory_bytes;
    bool partial;
    const char *partial_reason;
} paging_stats_t;

typedef struct {
    uint64_t virt_addr;
    uint64_t phys_addr;
    uint64_t size;
    paging_entry_flags_t flags;
} paging_mapping_info_t;

typedef bool (*paging_map_cb_t)(const paging_mapping_info_t *info, void *ctx);

typedef struct {
    uint64_t map_ops;
    uint64_t unmap_ops;
    uint64_t invlpg_ops;
    uint64_t tlb_flush_ops;
} paging_sw_counters_t;

#define PG_FAULT_HISTORY_SIZE 16U

typedef struct {
    uint64_t timestamp_ticks;
    uint64_t cr2;
    uint64_t err_code;
    uint64_t rip;
    bool present;
    bool write;
    bool user;
    bool reserved_bit;
    bool instr_fetch;
    bool pkey;
    bool sgx;
    const char *classification;
} paging_fault_record_t;

typedef struct {
    uint64_t total_faults;
    uint32_t history_count;
    paging_fault_record_t history[PG_FAULT_HISTORY_SIZE];
} paging_fault_stats_t;

typedef enum {
    PG_CHECK_PASS = 0,
    PG_CHECK_WARNING,
    PG_CHECK_FAIL,
    PG_CHECK_NOT_CHECKED
} paging_check_status_t;

typedef struct {
    const char *name;
    paging_check_status_t status;
    const char *detail;
} paging_check_item_t;

#define PG_MAX_CHECKS 12U

typedef struct {
    paging_check_item_t items[PG_MAX_CHECKS];
    uint32_t count;
    bool overall_pass;
} paging_check_report_t;

/* Core inspection API */
bool paging_phys_accessible(uint64_t phys_addr);
void paging_decode_flags(uint64_t entry, paging_level_t level,
                         uint8_t phys_bits, bool nx_enabled,
                         bool pke_enabled, paging_entry_flags_t *out);

bool paging_walk_address(uint64_t root_phys, uint8_t levels,
                         uint8_t virt_bits, uint8_t phys_bits,
                         bool nx_enabled, bool pke_enabled,
                         uint64_t virt, paging_walk_result_t *out);
bool paging_walk_active(uint64_t virt, paging_walk_result_t *out);

void paging_collect_stats(paging_stats_t *stats);
uint64_t paging_enumerate_mappings(uint64_t start_virt, uint64_t end_virt,
                                   uint64_t limit, paging_map_cb_t cb,
                                   void *ctx, bool *truncated);

void paging_run_checks(uint8_t filter_level, paging_check_report_t *report);

/* Software counters & fault instrumentation */
void paging_sw_inc_map(void);
void paging_sw_inc_unmap(void);
void paging_sw_inc_invlpg(void);
void paging_sw_inc_tlb_flush(void);
void paging_sw_get_counters(paging_sw_counters_t *out);

void paging_fault_record(uint64_t cr2, const registers_t *regs);
void paging_fault_get_stats(paging_fault_stats_t *out);
const char *paging_fault_classify(uint64_t err_code);

#endif /* MM_PAGING_INSPECT_H */
