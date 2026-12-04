; GDT & TSS loading routines (32-bit protected mode)
bits 32

section .text
global gdt_flush
global tss_flush

; void gdt_flush(uint32_t gdt_ptr_addr)
gdt_flush:
    mov eax, [esp + 4]
    lgdt [eax]

    ; Reload data segment registers with Kernel Data Selector (0x10)
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; Far jump to reload CS with Kernel Code Selector (0x08)
    jmp 0x08:.flush
.flush:
    ret

; void tss_flush(uint16_t tss_selector)
tss_flush:
    mov ax, [esp + 4]
    ltr ax
    ret
