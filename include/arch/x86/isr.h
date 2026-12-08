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
    uint64_t r15;
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t r11;
    uint64_t r10;
    uint64_t r9;
    uint64_t r8;
    uint64_t rdi;
    uint64_t rsi;
    uint64_t rbp;
    uint64_t rbx;
    uint64_t rdx;
    uint64_t rcx;
    uint64_t rax;
    uint64_t int_no;
    uint64_t err_code;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
} registers_t;

typedef void (*isr_handler_t)(registers_t *regs);

void isr_register_handler(uint8_t vector, isr_handler_t handler);

#endif /* ARCH_X86_ISR_H */
