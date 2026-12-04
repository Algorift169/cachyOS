# Cachy File System (CFS) On-Disk Format

## Overview (`include/fs/cfs.h`, `fs/cfs/cfs.c`)

CFS v1 (`CFS_MAGIC = 0x43465331`, `"CFS1"`) is a fixed-block, bitmap-allocated native filesystem designed for CachyOS.

- **Logical Block Size**: `4096` bytes (`8` × 512-byte sectors).
- **Endianness**: Little-endian (native x86).
- **Explicit Packing**: All on-disk structures are `__attribute__((packed))` and verified with `_Static_assert(sizeof(...) == 64)`.

## Disk Layout

| Block(s) | Region | Description |
| :--- | :--- | :--- |
| `0` | Superblock | `cfs_superblock_t` (64 bytes at offset 0, rest zeroed) |
| `1 .. bitmap_blocks` | Block Bitmap | 1 bit per block (`0` = free, `1` = used) |
| `inode_table_start ..` | Inode Table | Array of 64-byte `cfs_disk_inode_t` (64 inodes/block) |
| `data_start .. total_blocks-1` | Data Blocks | File contents and directory entry blocks |

## Superblock Validation

On mount and in `tools/mkfs_cfs.c`, CFS verifies:
1. `magic == 0x43465331` and `version == 1` and `block_size == 4096`.
2. FNV-1a 32-bit `checksum` over the first 60 bytes of `cfs_superblock_t`.
3. Geometry bounds (`bitmap_start`, `inode_table_start`, `data_start`, `total_blocks`, `root_inode`).

## Host Tooling (`tools/mkfs_cfs.c`)

- `build/mkfs_cfs format <image> <size_mb>`
- `build/mkfs_cfs add <image> <host_file> <cfs_name>`
- `build/mkfs_cfs info <image>`
