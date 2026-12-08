# CachyOS

CachyOS is a freestanding x86-64 operating system written in C11 and NASM Assembly. It boots through GRUB2 using the Multiboot2 protocol and targets the 64-bit long mode runtime.

## Implemented Subsystems

- **Boot & Architecture**: Multiboot2 entry, identity-mapped PML4 boot tables, 64-bit GDT/TSS, 64-bit context switching, and assembly interrupt/syscall entry points.
- **CPU & Interrupts**: 256-entry IDT, CPU exception handlers, PIC remapping, PIT scheduling timer, PS/2 keyboard events, and `int 0x80`-style syscall dispatch.
- **Memory Management**: 4 KiB bitmap PMM, x86-64 PML4/PDPT/PD/PT virtual memory, page-fault handling, and a kernel heap.
- **Processes & Scheduling**: Process control blocks, kernel stacks, process lifecycle, ready queues, and SJF, SRTF, round-robin, and priority schedulers.
- **Storage & Filesystems**: ATA PIO block devices, VFS, RAMFS, PROCFS, Blackhole, and the native CFS filesystem with a host-side image tool.
- **Shell & Applications**: Interactive text console, command parser, scheduling controls, filesystem commands, the Cachy text editor (`ced`), persistent root/guest authentication, sessions, and CUDO authorization.
- **Diagnostics**: VGA text display, COM1 serial logging, kernel panic handling, and the in-system dashboard.

## Shell Commands

The built-in shell includes `ls`, `cd`, `print`, `tree`, `proc`, `ps`, `services`, `meminfo`, `iostat`, `devinfo`, `top`, `scd`, `mkd`, `mkf`, `rm`, `ced`, `user`, `cudo`, `logout`, and `clear`.

## Build & Run

Install NASM, GCC or an x86-64 ELF toolchain, GRUB tools, QEMU, and the CFS build dependencies available on your host.

```bash
make all     # Build build/cachyos.elf
make os      # Build bootable GRUB ISO: build/cachyos.iso
make vdisk   # Build CFS virtual disk: build/disk.img
make launch  # Launch the ISO and disk image in QEMU
make test    # Run headless boot and self-test verification
make debug   # Launch QEMU with GDB server at -s -S
make clean   # Remove build output and generated logs
```

For a normal run:

```bash
make all
make os
make launch
```

`make launch` uses QEMU with `4G` of RAM and logs serial output to `os.log`.
