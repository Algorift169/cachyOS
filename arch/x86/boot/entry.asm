; CachyOS 64-bit x86_64 Multiboot2 Entry Point
; GRUB loads us in 32-bit protected mode with:
;   EAX = 0x36D76289 (Multiboot2 bootloader magic)
;   EBX = physical address of Multiboot2 information structure

%define MULTIBOOT2_HEADER_MAGIC     0xE85250D6
%define MULTIBOOT2_ARCH_I386        0
%define KERNEL_STACK_SIZE           16384

section .multiboot2
align 8
mb2_header_start:
    dd MULTIBOOT2_HEADER_MAGIC
    dd MULTIBOOT2_ARCH_I386
    dd mb2_header_end - mb2_header_start
    dd -(MULTIBOOT2_HEADER_MAGIC + MULTIBOOT2_ARCH_I386 + (mb2_header_end - mb2_header_start))

    ; End tag (type = 0, flags = 0, size = 8)
    align 8
    dw 0
    dw 0
    dd 8
mb2_header_end:

section .bss
align 4096
boot_pml4:
    resb 4096
boot_pdpt:
    resb 4096
boot_pd:
    resb 4096

align 16
stack_bottom:
    resb KERNEL_STACK_SIZE
stack_top:

section .rodata
align 8
gdt64:
    dq 0x0000000000000000          ; 0x00: Null
    dq 0x00AF9A000000FFFF          ; 0x08: 64-bit Kernel Code
    dq 0x00AF92000000FFFF          ; 0x10: 64-bit Kernel Data
gdt64_ptr:
    dw $ - gdt64 - 1
    dq gdt64

section .text
bits 32
global _start
extern kernel_main

_start:
    cli
    mov esp, stack_top

    ; Preserve Multiboot2 magic (eax) and info ptr (ebx) in edi/esi
    mov edi, eax
    mov esi, ebx

    ; Zero boot page tables
    push edi
    mov edi, boot_pml4
    xor eax, eax
    mov ecx, (4096 * 3) / 4
    rep stosd
    pop edi

    ; PML4[0] -> boot_pdpt (Present | Write)
    mov eax, boot_pdpt
    or eax, 0x03
    mov [boot_pml4], eax

    ; PDPT[0] -> boot_pd (Present | Write)
    mov eax, boot_pd
    or eax, 0x03
    mov [boot_pdpt], eax

    ; Identity-map first 1 GiB using 512 x 2 MiB huge pages
    mov ecx, 0
.map_pd:
    mov eax, 0x200000
    mul ecx
    or eax, 0x83                    ; Present | Write | Page Size (2 MiB)
    mov [boot_pd + ecx * 8], eax
    mov dword [boot_pd + ecx * 8 + 4], 0
    inc ecx
    cmp ecx, 512
    jl .map_pd

    ; Enable PAE (CR4.PAE = bit 5)
    mov eax, cr4
    or eax, (1 << 5)
    mov cr4, eax

    ; Load PML4 into CR3
    mov eax, boot_pml4
    mov cr3, eax

    ; Enable Long Mode (EFER.LME = bit 8)
    mov ecx, 0xC0000080
    rdmsr
    or eax, (1 << 8)
    wrmsr

    ; Enable Paging (CR0.PG = bit 31)
    mov eax, cr0
    or eax, (1 << 31)
    mov cr0, eax

    ; Load 64-bit GDT and far jump to 64-bit code segment
    lgdt [gdt64_ptr]
    jmp 0x08:long_mode_start

bits 64
long_mode_start:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov rsp, stack_top
    xor rbp, rbp

    ; rdi = magic, rsi = mb2_addr (zero-extended from edi/esi)
    call kernel_main

.hang:
    cli
    hlt
    jmp .hang
