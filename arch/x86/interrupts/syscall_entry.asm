; int 0x80 System Call Entry Stub (64-bit x86_64)
bits 64

section .text
global isr_syscall
extern syscall_dispatch

isr_syscall:
    push qword 0        ; dummy err_code
    push qword 0x80     ; int_no

    push rax
    push rcx
    push rdx
    push rbx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    mov rdi, rsp        ; registers_t *regs
    call syscall_dispatch

    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    pop rdx
    pop rcx
    pop rax

    add rsp, 16
    iretq
