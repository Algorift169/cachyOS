; 64-bit x86_64 context switching routine
; void ctx_switch(cpu_context_t *old_ctx, const cpu_context_t *new_ctx)
; rdi = old_ctx, rsi = new_ctx
; Layout of cpu_context_t (each field 8 bytes):
;   0: rsp, 8: rbp, 16: rbx, 24: r12, 32: r13, 40: r14, 48: r15, 56: rip, 64: rflags
bits 64

section .text
global ctx_switch

ctx_switch:
    test rdi, rdi
    jz .restore

    ; Save callee-saved registers
    mov [rdi + 8],  rbp
    mov [rdi + 16], rbx
    mov [rdi + 24], r12
    mov [rdi + 32], r13
    mov [rdi + 40], r14
    mov [rdi + 48], r15

    ; Save return address (RIP) and caller RSP (after return address)
    mov rax, [rsp]
    mov [rdi + 56], rax
    lea rax, [rsp + 8]
    mov [rdi + 0],  rax

    ; Save RFLAGS
    pushfq
    pop rax
    mov [rdi + 64], rax

.restore:
    ; Switch to new stack and restore callee-saved registers
    mov rsp, [rsi + 0]
    mov rbp, [rsi + 8]
    mov rbx, [rsi + 16]
    mov r12, [rsi + 24]
    mov r13, [rsi + 32]
    mov r14, [rsi + 40]
    mov r15, [rsi + 48]

    ; Restore RFLAGS (including IF)
    mov rax, [rsi + 64]
    push rax
    popfq

    ; Jump to saved RIP
    jmp qword [rsi + 56]
