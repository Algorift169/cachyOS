#ifndef ARCH_X86_IDT_H
#define ARCH_X86_IDT_H

#include <stdint.h>

#define IDT_NUM_ENTRIES 256

/* Gate type / attribute flags */
#define IDT_FLAG_PRESENT      0x80
#define IDT_FLAG_RING0        0x00
#define IDT_FLAG_RING3        0x60
#define IDT_FLAG_INT_GATE_64  0x0E
#define IDT_FLAG_TRAP_GATE_64 0x0F

#define IDT_KERNEL_INT_GATE   (IDT_FLAG_PRESENT | IDT_FLAG_RING0 | IDT_FLAG_INT_GATE_64)
#define IDT_USER_INT_GATE     (IDT_FLAG_PRESENT | IDT_FLAG_RING3 | IDT_FLAG_INT_GATE_64)

/* 16-byte 64-bit IDT entry */
typedef struct __attribute__((packed)) {
    uint16_t base_low;
    uint16_t sel;
    uint8_t  ist;
    uint8_t  flags;
    uint16_t base_mid;
    uint32_t base_high;
    uint32_t reserved0;
} idt_entry_t;

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} idt_ptr_t;

void idt_init(void);
void idt_set_gate(uint8_t num, uint64_t base, uint16_t sel, uint8_t flags);

#endif /* ARCH_X86_IDT_H */
