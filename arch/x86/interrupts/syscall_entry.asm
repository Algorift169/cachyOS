; int 0x80 System Call Entry Stub (32-bit x86)
bits 32

section .text
global isr_syscall
extern syscall_dispatch

isr_syscall:
    push dword 0        ; dummy err_code
    push dword 0x80     ; int_no

    pusha

    xor eax, eax
    mov ax, ds
    push eax

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push esp            ; registers_t *regs
    call syscall_dispatch
    add esp, 4

    pop eax
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    popa
    add esp, 8
    iret
