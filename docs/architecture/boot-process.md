# CachyOS Boot Process

## Overview

CachyOS boots as a 64-bit ELF kernel (`build/cachyos.elf`) loaded by **GRUB2** via the **Multiboot2** specification.

## Boot Sequence

1. **GRUB2 & Multiboot2**:
   - `boot/grub/grub.cfg` directs GRUB to load `/boot/cachyos.elf` using `multiboot2`.
   - `arch/x86/boot/entry.asm` places the `.multiboot2` header within the first 32 KiB of the kernel image, 8-byte aligned, with magic `0xE85250D6` and architecture `0` (i386 protected mode).
   - GRUB enters 32-bit protected mode (A20 enabled, flat segments, paging disabled) and jumps to `_start` with:
     - `EAX` = `0x36D76289` (Multiboot2 bootloader magic)
     - `EBX` = physical address of the Multiboot2 information structure

2. **Assembly Early Entry (`arch/x86/boot/entry.asm`)**:
   - Disables interrupts (`cli`).
   - Initializes a 16 KiB kernel stack (`stack_bottom`..`stack_top` in `.bss`).
   - Clears `EFLAGS`.
   - Pushes `EBX` and `EAX` onto the stack and calls `kernel_main(uint32_t magic, uint32_t mb2_addr)`.

3. **C Kernel Initialization (`kernel/main.c`)**:
   - Initializes `vga_init()` (80×25 text mode at `0xB8000`) and `serial_init()` (COM1 `0x3F8`).
   - Verifies `magic == 0x36D76289`; panics if invalid.
   - Initializes CPU & interrupt subsystems: `gdt_init()`, `idt_init()`, `pic_init()`, `timer_init(100)`, `keyboard_init()`.
   - Initializes memory subsystems: `pmm_init(mb2_addr)`, `vmm_init()`, `heap_init()`.
   - Enables hardware interrupts (`sti`).
   - Initializes storage & filesystems: `ata_init()`, `vfs_init()`, `ramfs_register()`, `cfs_register()`, mounts `hda` (`cfs`) at `/` and `ramfs` at `/ram`.
   - Initializes `process_init()` and `syscall_init()`.
   - Initializes persistent authentication storage after CFS root mounting.
   - Runs kernel verification tests in test builds.
   - In normal builds, presents first-boot root setup or the UID/password login screen before `shell_init()`.
   - Creates a test-only passwordless root fixture only in `CACHYOS_TEST_MODE` builds.
   - Runs the kernel verification suite (`test_memory_subsystems()`, `test_filesystem_and_syscalls()`).
