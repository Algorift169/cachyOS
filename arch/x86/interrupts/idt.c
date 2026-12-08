#include "arch/x86/idt.h"
#include "arch/x86/gdt.h"
#include "kernel/log.h"
#include "lib/string.h"

static idt_entry_t idt_entries[IDT_NUM_ENTRIES];
static idt_ptr_t   idt_ptr;

extern void idt_flush(uint64_t idt_ptr_addr);

/* Exception stubs 0..31 */
extern void isr0(void);
extern void isr1(void);
extern void isr2(void);
extern void isr3(void);
extern void isr4(void);
extern void isr5(void);
extern void isr6(void);
extern void isr7(void);
extern void isr8(void);
extern void isr9(void);
extern void isr10(void);
extern void isr11(void);
extern void isr12(void);
extern void isr13(void);
extern void isr14(void);
extern void isr15(void);
extern void isr16(void);
extern void isr17(void);
extern void isr18(void);
extern void isr19(void);
extern void isr20(void);
extern void isr21(void);
extern void isr22(void);
extern void isr23(void);
extern void isr24(void);
extern void isr25(void);
extern void isr26(void);
extern void isr27(void);
extern void isr28(void);
extern void isr29(void);
extern void isr30(void);
extern void isr31(void);

/* IRQ stubs 0..15 */
extern void irq0(void);
extern void irq1(void);
extern void irq2(void);
extern void irq3(void);
extern void irq4(void);
extern void irq5(void);
extern void irq6(void);
extern void irq7(void);
extern void irq8(void);
extern void irq9(void);
extern void irq10(void);
extern void irq11(void);
extern void irq12(void);
extern void irq13(void);
extern void irq14(void);
extern void irq15(void);

void idt_set_gate(uint8_t num, uint64_t base, uint16_t sel, uint8_t flags) {
    idt_entries[num].base_low = (uint16_t)(base & 0xFFFFULL);
    idt_entries[num].base_mid = (uint16_t)((base >> 16) & 0xFFFFULL);
    idt_entries[num].base_high = (uint32_t)((base >> 32) & 0xFFFFFFFFULL);
    idt_entries[num].sel = sel;
    idt_entries[num].ist = 0;
    idt_entries[num].flags = flags;
    idt_entries[num].reserved0 = 0;
}

void idt_init(void) {
    memset(idt_entries, 0, sizeof(idt_entries));

    idt_ptr.limit = (uint16_t)(sizeof(idt_entry_t) * IDT_NUM_ENTRIES - 1U);
    idt_ptr.base = (uint64_t)(uintptr_t)&idt_entries[0];

    void (*const isr_stubs[32])(void) = {
        isr0,  isr1,  isr2,  isr3,  isr4,  isr5,  isr6,  isr7,
        isr8,  isr9,  isr10, isr11, isr12, isr13, isr14, isr15,
        isr16, isr17, isr18, isr19, isr20, isr21, isr22, isr23,
        isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31,
    };

    for (uint8_t i = 0; i < 32; i++) {
        idt_set_gate(i, (uint64_t)(uintptr_t)isr_stubs[i], GDT_KERNEL_CODE_SEL,
                     IDT_KERNEL_INT_GATE);
    }

    void (*const irq_stubs[16])(void) = {
        irq0, irq1, irq2,  irq3,  irq4,  irq5,  irq6,  irq7,
        irq8, irq9, irq10, irq11, irq12, irq13, irq14, irq15,
    };

    for (uint8_t i = 0; i < 16; i++) {
        idt_set_gate((uint8_t)(32 + i), (uint64_t)(uintptr_t)irq_stubs[i],
                     GDT_KERNEL_CODE_SEL, IDT_KERNEL_INT_GATE);
    }

    idt_flush((uint64_t)(uintptr_t)&idt_ptr);
    klog_ok("idt", "IDT initialized (%u gates, exceptions + IRQs)",
            IDT_NUM_ENTRIES);
}
