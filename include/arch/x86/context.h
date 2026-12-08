#ifndef ARCH_X86_CONTEXT_H
#define ARCH_X86_CONTEXT_H

#include <stdint.h>

/*
 * 64-bit x86_64 callee-saved + execution context for cooperative and
 * interrupt-driven kernel context switches.
 * Offsets must match arch/x86/cpu/context_switch.asm.
 */
typedef struct __attribute__((packed))
{
    uint64_t rsp;    /* +0  */
    uint64_t rbp;    /* +8  */
    uint64_t rbx;    /* +16 */
    uint64_t r12;    /* +24 */
    uint64_t r13;    /* +32 */
    uint64_t r14;    /* +40 */
    uint64_t r15;    /* +48 */
    uint64_t rip;    /* +56 */
    uint64_t rflags; /* +64 */
} cpu_context_t;

void ctx_switch(cpu_context_t *old_ctx, const cpu_context_t *new_ctx);

#endif /* ARCH_X86_CONTEXT_H */
