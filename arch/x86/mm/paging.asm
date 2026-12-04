; 32-bit x86 paging enable routine
bits 32

section .text
global paging_enable

; void paging_enable(uint32_t page_directory_phys)
paging_enable:
    mov eax, [esp + 4]
    mov cr3, eax

    mov eax, cr0
    or eax, 0x80000000      ; Set CR0.PG (bit 31)
    mov cr0, eax
    ret
