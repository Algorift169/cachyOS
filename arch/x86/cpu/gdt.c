#include "arch/x86/gdt.h"
#include "kernel/log.h"
#include "lib/string.h"

#define GDT_NUM_ENTRIES 6

static gdt_entry_t gdt_entries[GDT_NUM_ENTRIES];
static gdt_ptr_t   gdt_ptr;
static tss_entry_t tss_entry;

extern void gdt_flush(uint32_t gdt_ptr_addr);
extern void tss_flush(uint16_t tss_selector);

static void gdt_set_gate(int idx, uint32_t base, uint32_t limit, uint8_t access,
                         uint8_t gran) {
    gdt_entries[idx].base_low = (uint16_t)(base & 0xFFFFU);
    gdt_entries[idx].base_mid = (uint8_t)((base >> 16) & 0xFFU);
    gdt_entries[idx].base_high = (uint8_t)((base >> 24) & 0xFFU);

    gdt_entries[idx].limit_low = (uint16_t)(limit & 0xFFFFU);
    gdt_entries[idx].granularity = (uint8_t)((limit >> 16) & 0x0FU);
    gdt_entries[idx].granularity |= (uint8_t)(gran & 0xF0U);
    gdt_entries[idx].access = access;
}

static void write_tss(int idx, uint16_t ss0, uint32_t esp0) {
    uint32_t base = (uint32_t)&tss_entry;
    uint32_t limit = sizeof(tss_entry_t) - 1;

    memset(&tss_entry, 0, sizeof(tss_entry_t));
    tss_entry.ss0 = ss0;
    tss_entry.esp0 = esp0;
    tss_entry.iomap_base = sizeof(tss_entry_t);

    /* Present=1, DPL=0, Type=0x9 (32-bit available TSS) -> 0x89 */
    gdt_set_gate(idx, base, limit, 0x89, 0x00);
}

void tss_set_kernel_stack(uint32_t esp0) {
    tss_entry.esp0 = esp0;
}

void gdt_init(void) {
    gdt_ptr.limit = (uint16_t)(sizeof(gdt_entry_t) * GDT_NUM_ENTRIES - 1);
    gdt_ptr.base = (uint32_t)&gdt_entries[0];

    /* 0x00: Null descriptor */
    gdt_set_gate(0, 0, 0, 0, 0);
    /* 0x08: Kernel Code (Base=0, Limit=4GiB, Ring 0, Exec/Read, 4KiB gran, 32-bit) */
    gdt_set_gate(1, 0, 0xFFFFFU, 0x9A, 0xCF);
    /* 0x10: Kernel Data (Base=0, Limit=4GiB, Ring 0, Read/Write, 4KiB gran, 32-bit) */
    gdt_set_gate(2, 0, 0xFFFFFU, 0x92, 0xCF);
    /* 0x18: User Code (Base=0, Limit=4GiB, Ring 3, Exec/Read, 4KiB gran, 32-bit) */
    gdt_set_gate(3, 0, 0xFFFFFU, 0xFA, 0xCF);
    /* 0x20: User Data (Base=0, Limit=4GiB, Ring 3, Read/Write, 4KiB gran, 32-bit) */
    gdt_set_gate(4, 0, 0xFFFFFU, 0xF2, 0xCF);
    /* 0x28: TSS */
    write_tss(5, GDT_KERNEL_DATA_SEL, 0);

    gdt_flush((uint32_t)&gdt_ptr);
    tss_flush(GDT_TSS_SEL);

    klog_ok("gdt", "GDT initialized (%u descriptors, TSS @ 0x%02x)",
            GDT_NUM_ENTRIES, GDT_TSS_SEL);
}
