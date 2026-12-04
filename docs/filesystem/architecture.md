# CachyOS Persistent Filesystem Architecture

## 1. Overview

CachyOS uses a custom 32-bit x86 kernel with a Virtual Filesystem (`vfs`), an ATA PIO block-device driver (`hda`), and the **CachyOS Filesystem (`cfs`)** mounted persistently at `/`. Virtual filesystems are layered on top of `/` for runtime process inspection (`/process`), discard semantics (`/blackhole`), and temporary RAM scratch (`/ram`).

## 2. Disk Layout (`CFS v1` on `hda`)

- **Block Size**: 4096 bytes (8 x 512-byte ATA sectors)
- **Block 0**: 64-byte `cfs_superblock_t` with `CFS_MAGIC` (`0x43465331`), free block/inode counts, layout pointers, and FNV-1a checksum.
- **Block 1**: Data block allocation bitmap.
- **Blocks 2..5**: Inode table (`cfs_disk_inode_t`, 64 bytes each, 256 inodes total, storing `type`, `mode`, `uid`, `gid`, `size`, `blocks_used`, `ctime`, `mtime`, and 10 direct block pointers).
- **Blocks 6..1023**: Data blocks for files and directories.

## 3. Boot & Mount Sequence

1. GRUB2 Multiboot2 loads `build/cachyos.elf`.
2. Kernel initializes GDT, IDT, PIC, PIT (100 Hz), PS/2 keyboard, PMM, VMM, and kernel heap.
3. `blkdev_init()` and `ata_pio_init()` probe and register `hda`.
4. `vfs_init()` registers `ramfs`, `cfs`, `procfs`, and `blackhole`.
5. `cfs_fsck("hda")` verifies superblock magic, version, checksum, and free counts.
6. `vfs_mount("cfs", "/", hda)` mounts the persistent root filesystem (kernel panics if `hda` is missing or mount fails).
7. `rootfs_init_hierarchy()` verifies/creates the 33-directory root hierarchy, mounts `/process` (`procfs`) and `/blackhole` (`blackhole`), and appends boot/system logs.
8. `cudo_init()` loads salted/hashed user credentials from `/cudo/config/users.db`.
9. `recovery_init()` ensures `/recovery/default/default.snap` exists and readies `/backtrack/history.log`.

## 4. Installation & Verification

```bash
make clean
make test-persist
```

`make test-persist` formats `build/disk.img`, boots CachyOS in QEMU (Boot 1) to write persistent files, configs, logs, snapshots, and isolated user accounts, then reboots QEMU on the **same** `build/disk.img` (Boot 2) to verify all state survived reboot.

## 5. Recovery & Backtrack

- Snapshots are stored on disk under `/recovery/default/`, `/recovery/latest/`, and `/recovery/timesnaps/snap_<tick>.dat` with `RECOVERY_MAGIC` (`0x52454356`) and FNV-1a checksums.
- `recovery_validate_snapshot()` verifies snapshot integrity before `recovery_restore_snapshot()` restores `/system/config/system.conf` and `/boot/config/boot.conf` without touching `/users/`.
- System configuration changes and restorations are recorded in `/backtrack/history.log`.
