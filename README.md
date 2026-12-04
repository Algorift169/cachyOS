# CachyOS — 32-bit Operating System

CachyOS is a freestanding 32-bit x86 (`i386`) operating system kernel written in **C11** and **NASM Assembly**, booted by **GRUB2** via **Multiboot2**.

## Implemented Subsystems

- **Boot & Logging**: Multiboot2 ELF32 entry (`arch/x86/boot/entry.asm`), 80×25 VGA text mode (`drivers/video/vga.c`), COM1 serial debug (`drivers/serial/serial.c`), structured logging & kernel panic.
- **CPU & Interrupts**: GDT + TSS (`arch/x86/cpu/gdt.c`), 256-entry IDT + CPU exception handlers (`arch/x86/interrupts/`), 8259 PIC remapping, PIT timer (`drivers/timer/pit.c`), PS/2 keyboard (`drivers/keyboard/keyboard.c`).
- **Memory Management**: Multiboot2 memory map parser, 4 KiB bitmap PMM (`mm/pmm/pmm.c`), 32-bit paging VMM (`mm/vmm/vmm.c`), free-list kernel heap (`mm/heap/heap.c`).
- **Storage & Filesystems**: Block device layer + ATA PIO driver (`drivers/storage/`), VFS (`fs/vfs/vfs.c`), RAMFS (`fs/ramfs/ramfs.c`), custom native **CFS** filesystem (`fs/cfs/cfs.c`) + host tool (`tools/mkfs_cfs.c`).
- **Process & System Calls**: Process foundation (`kernel/process/process.c`) and `int 0x80` syscall dispatcher (`kernel/syscall/syscall.c`).

## Build & Run

```bash
make all     # Build build/cachyos.elf
make os      # Build bootable GRUB ISO (build/cachyos.iso)
make vdisk   # Build CFS virtual disk image (build/disk.img)
make launch  # Launch QEMU with build/cachyos.iso, build/disk.img, 4 GiB RAM, and ./os.log
make test    # Headless QEMU boot & self-test verification (writes ./os.log)
make debug   # Launch QEMU paused with GDB server (-s -S)
make clean   # Remove build/ and os.log
```
