#include "arch/x86/gdt.h"
#include "kernel/log.h"
#include "lib/string.h"

/* 5 standard 8-byte descriptors + 1 16-byte 64-bit TSS descriptor (2 slots) */
#define GDT_NUM_ENTRIES 7

static gdt_entry_t gdt_entries[GDT_NUM_ENTRIES];
static gdt_ptr_t   gdt_ptr;
static tss_entry_t tss_entry;

extern void gdt_flush(uint64_t gdt_ptr_addr);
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

static void write_tss(int idx, uint64_t rsp0) {
    uint64_t base = (uint64_t)(uintptr_t)&tss_entry;
    uint32_t limit = (uint32_t)(sizeof(tss_entry_t) - 1U);

    memset(&tss_entry, 0, sizeof(tss_entry_t));
    tss_entry.rsp0 = rsp0;
    tss_entry.iomap_base = (uint16_t)sizeof(tss_entry_t);

    /* Lower 8 bytes of 64-bit TSS descriptor (Present=1, DPL=0, Type=0x9) */
    gdt_set_gate(idx, (uint32_t)(base & 0xFFFFFFFFULL), limit, 0x89, 0x00);

    /* Upper 8 bytes: base[63:32] + reserved */
    uint32_t *upper = (uint32_t *)&gdt_entries[idx + 1];
    upper[0] = (uint32_t)(base >> 32);
    upper[1] = 0U;
}

void tss_set_kernel_stack(uint64_t rsp0) {
    tss_entry.rsp0 = rsp0;
}

void gdt_init(void) {
    gdt_ptr.limit = (uint16_t)(sizeof(gdt_entry_t) * GDT_NUM_ENTRIES - 1U);
    gdt_ptr.base = (uint64_t)(uintptr_t)&gdt_entries[0];

    /* 0x00: Null descriptor */
    gdt_set_gate(0, 0, 0, 0, 0);
    /* 0x08: 64-bit Kernel Code (L=1, D=0 -> gran=0xAF) */
    gdt_set_gate(1, 0, 0xFFFFFU, 0x9A, 0xAF);
    /* 0x10: 64-bit Kernel Data */
    gdt_set_gate(2, 0, 0xFFFFFU, 0x92, 0xCF);
    /* 0x18: 64-bit User Code (L=1, D=0 -> gran=0xAF) */
    gdt_set_gate(3, 0, 0xFFFFFU, 0xFA, 0xAF);
    /* 0x20: 64-bit User Data */
    gdt_set_gate(4, 0, 0xFFFFFU, 0xF2, 0xCF);
    /* 0x28: 64-bit TSS (occupies slots 5 and 6) */
    write_tss(5, 0ULL);

    gdt_flush((uint64_t)(uintptr_t)&gdt_ptr);
    tss_flush(GDT_TSS_SEL);

    klog_ok("gdt", "GDT initialized (%u descriptors, TSS @ 0x%02x)",
            GDT_NUM_ENTRIES, GDT_TSS_SEL);
}
