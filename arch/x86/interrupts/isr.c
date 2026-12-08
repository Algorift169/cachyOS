#include "arch/x86/isr.h"
#include "arch/x86/io.h"
#include "arch/x86/pic.h"
#include "kernel/log.h"
#include "kernel/panic.h"

static isr_handler_t interrupt_handlers[256];

static const char *const exception_names[32] = {
    "Division By Zero (#DE)",
    "Debug (#DB)",
    "Non-Maskable Interrupt (NMI)",
    "Breakpoint (#BP)",
    "Overflow (#OF)",
    "Bound Range Exceeded (#BR)",
    "Invalid Opcode (#UD)",
    "Device Not Available (#NM)",
    "Double Fault (#DF)",
    "Coprocessor Segment Overrun",
    "Invalid TSS (#TS)",
    "Segment Not Present (#NP)",
    "Stack-Segment Fault (#SS)",
    "General Protection Fault (#GP)",
    "Page Fault (#PF)",
    "Reserved (15)",
    "x87 Floating-Point (#MF)",
    "Alignment Check (#AC)",
    "Machine Check (#MC)",
    "SIMD Floating-Point (#XM)",
    "Virtualization (#VE)",
    "Control Protection (#CP)",
    "Reserved (22)",
    "Reserved (23)",
    "Reserved (24)",
    "Reserved (25)",
    "Reserved (26)",
    "Reserved (27)",
    "Hypervisor Injection (#HV)",
    "VMM Communication (#VC)",
    "Security Exception (#SX)",
    "Reserved (31)",
};

void isr_register_handler(uint8_t vector, isr_handler_t handler)
{
    interrupt_handlers[vector] = handler;
}

static void handle_exception(registers_t *regs)
{
    uint32_t vec = regs->int_no;
    const char *name = (vec < 32) ? exception_names[vec] : "Unknown Exception";

    klog_error("cpu", "Exception %u: %s (err=0x%llx)", vec, name,
               (unsigned long long)regs->err_code);
    klog_error("cpu", "  RIP=0x%llx CS=0x%04x RFLAGS=0x%llx RSP=0x%llx",
               (unsigned long long)regs->rip, (uint32_t)(regs->cs & 0xFFFFU),
               (unsigned long long)regs->rflags, (unsigned long long)regs->rsp);
    klog_error("cpu", "  RAX=0x%llx RBX=0x%llx RCX=0x%llx RDX=0x%llx",
               (unsigned long long)regs->rax, (unsigned long long)regs->rbx,
               (unsigned long long)regs->rcx, (unsigned long long)regs->rdx);

    if (vec == EXC_PAGE_FAULT)
    {
        uint64_t cr2 = cpu_read_cr2();
        klog_error("cpu", "  CR2=0x%llx (%s %s %s)", (unsigned long long)cr2,
                   (regs->err_code & 0x1U) ? "protection-violation" : "not-present",
                   (regs->err_code & 0x2U) ? "write" : "read",
                   (regs->err_code & 0x4U) ? "user" : "kernel");
    }

    /* Breakpoint / Debug are non-fatal if no custom handler is installed */
    if (vec == EXC_BREAKPOINT || vec == EXC_DEBUG)
    {
        return;
    }

    PANIC("Unhandled CPU exception %u (%s) at RIP=0x%llx", vec, name,
          (unsigned long long)regs->rip);
}

void isr_dispatch(registers_t *regs)
{
    uint32_t vec = regs->int_no;

    if (vec < 256 && interrupt_handlers[vec] != 0)
    {
        interrupt_handlers[vec](regs);
    }
    else if (vec < 32)
    {
        handle_exception(regs);
    }

    /* Send EOI for hardware IRQs (32..47) */
    if (vec >= IRQ_BASE && vec < IRQ_BASE + 16)
    {
        pic_send_eoi((uint8_t)(vec - IRQ_BASE));
    }
}
