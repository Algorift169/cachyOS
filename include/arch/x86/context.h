#ifndef ARCH_X86_CONTEXT_H
#define ARCH_X86_CONTEXT_H

#include <stdint.h>

/*
 * 32-bit x86 callee-saved + execution context for cooperative and
 * interrupt-driven kernel context switches.
 * Offsets must match arch/x86/cpu/context_switch.asm.
 */
typedef struct __attribute__((packed)) {
    uint32_t esp;    /* +0  */
    uint32_t ebp;    /* +4  */
    uint32_t ebx;    /* +8  */
    uint32_t esi;    /* +12 */
    uint32_t edi;    /* +16 */
    uint32_t eip;    /* +20 */
    uint32_t eflags; /* +24 */
} cpu_context_t;

void ctx_switch(cpu_context_t *old_ctx, const cpu_context_t *new_ctx);

#endif /* ARCH_X86_CONTEXT_H */
