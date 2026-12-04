; CachyOS 32-bit x86 Multiboot2 Entry Point
; Expects GRUB to load us in 32-bit protected mode with:
;   EAX = 0x36D76289 (Multiboot2 bootloader magic)
;   EBX = physical address of Multiboot2 information structure

bits 32

%define MULTIBOOT2_HEADER_MAGIC     0xE85250D6
%define MULTIBOOT2_ARCH_I386        0
%define MULTIBOOT2_BOOTLOADER_MAGIC 0x36D76289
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
align 16
stack_bottom:
    resb KERNEL_STACK_SIZE
stack_top:

section .text
global _start
extern kernel_main

_start:
    cli

    ; Establish 16 KiB kernel stack (16-byte aligned)
    mov esp, stack_top
    mov ebp, 0

    ; Reset EFLAGS
    push 0
    popf

    ; Pass Multiboot2 info pointer (ebx) and magic (eax) to kernel_main(magic, mb2_addr)
    ; System V i386 ABI: push right-to-left
    push ebx
    push eax

    call kernel_main

    ; Should kernel_main ever return, halt CPU safely
.hang:
    cli
    hlt
    jmp .hang
