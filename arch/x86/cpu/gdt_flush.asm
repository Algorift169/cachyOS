; GDT & TSS loading routines (64-bit long mode)
bits 64

section .text
global gdt_flush
global tss_flush

; void gdt_flush(uint64_t gdt_ptr_addr)
gdt_flush:
    lgdt [rdi]

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; Far return to reload CS with Kernel Code Selector (0x08)
    push 0x08
    lea rax, [rel .flush]
    push rax
    retfq
.flush:
    ret

; void tss_flush(uint16_t tss_selector)
tss_flush:
    mov ax, di
    ltr ax
    ret
