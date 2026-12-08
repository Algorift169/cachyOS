; 64-bit x86_64 paging routine
bits 64

section .text
global paging_enable

; void paging_enable(uint64_t pml4_phys)
paging_enable:
    mov cr3, rdi
    ret
