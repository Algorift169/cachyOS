; 32-bit x86 context switching routine
; void ctx_switch(cpu_context_t *old_ctx, const cpu_context_t *new_ctx)
bits 32

section .text
global ctx_switch

ctx_switch:
    mov eax, [esp + 4]      ; old_ctx
    mov edx, [esp + 8]      ; new_ctx

    test eax, eax
    jz .restore

    ; Save callee-saved registers
    mov [eax + 4],  ebp
    mov [eax + 8],  ebx
    mov [eax + 12], esi
    mov [eax + 16], edi

    ; Save return address (EIP) and caller ESP (after return address)
    mov ecx, [esp]
    mov [eax + 20], ecx
    lea ecx, [esp + 4]
    mov [eax + 0],  ecx

    ; Save EFLAGS
    pushf
    pop ecx
    mov [eax + 24], ecx

.restore:
    ; Switch to new stack and restore callee-saved registers
    mov esp, [edx + 0]
    mov ebp, [edx + 4]
    mov ebx, [edx + 8]
    mov esi, [edx + 12]
    mov edi, [edx + 16]

    ; Restore EFLAGS (including IF)
    mov eax, [edx + 24]
    push eax
    popf

    ; Jump to saved EIP (or process_entry_trampoline for new processes)
    jmp dword [edx + 20]
