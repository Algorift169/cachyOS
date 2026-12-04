#ifndef ARCH_X86_ISR_H
#define ARCH_X86_ISR_H

#include <stdint.h>

/* IRQ numbers mapped to IDT vectors 32..47 */
#define IRQ_BASE 32
#define IRQ0     32 /* PIT Timer */
#define IRQ1     33 /* PS/2 Keyboard */
#define IRQ14    46 /* Primary ATA */
#define IRQ15    47 /* Secondary ATA */

/* CPU exception vectors */
#define EXC_DIVIDE_ERROR     0
#define EXC_DEBUG            1
#define EXC_NMI              2
#define EXC_BREAKPOINT       3
#define EXC_OVERFLOW         4
#define EXC_BOUND_RANGE      5
#define EXC_INVALID_OPCODE   6
#define EXC_DEVICE_NA        7
#define EXC_DOUBLE_FAULT     8
#define EXC_INVALID_TSS      10
#define EXC_SEG_NOT_PRESENT  11
#define EXC_STACK_SEG_FAULT  12
#define EXC_GENERAL_PROT     13
#define EXC_PAGE_FAULT       14

typedef struct __attribute__((packed)) {
    uint32_t ds;
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t esp_dummy;
    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;
    uint32_t int_no;
    uint32_t err_code;
    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;
    uint32_t useresp;
    uint32_t ss;
} registers_t;

typedef void (*isr_handler_t)(registers_t *regs);

void isr_register_handler(uint8_t vector, isr_handler_t handler);

#endif /* ARCH_X86_ISR_H */
