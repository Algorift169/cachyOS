# Virtual Filesystem (VFS)

## Overview (`fs/vfs/vfs.c`, `include/fs/vfs.h`)

The VFS decouples filesystem-independent kernel and syscall operations from concrete filesystem drivers (`cfs`, `ramfs`).

## Core Abstractions

- **`vfs_fs_t`**: Registered filesystem type (`name`, `mount`, `unmount`).
- **`vfs_node_t`**: In-memory vnode representing a file, directory, or device, holding `inode`, `type`, `size`, `mode`, `refcount`, and `vfs_node_ops_t *ops`.
- **`vfs_node_ops_t`**: Per-filesystem callbacks (`open`, `close`, `read`, `write`, `readdir`, `finddir`, `create`, `mkdir`, `unlink`, `stat`).
- **Mount Table**: Up to `VFS_MAX_MOUNTS` (8) mount points, resolved using longest-prefix matching (e.g., `/ram/...` routes to `/ram`, while `/...` routes to `/`).
- **File Descriptors**: Global table of `VFS_MAX_FDS` (64) open file descriptors (`0..2` reserved for stdin/stdout/stderr, `3..63` for VFS files).

## Filesystems

- **CFS (`fs/cfs/cfs.c`)**: Mounted at `/` on `hda` when an ATA disk is present.
- **Authentication records**: Persisted under `/system/services/auth` and read only through the authentication storage layer, never directly through ATA.
- **Credential context**: VFS operations use root/guest UID and GID credentials established by the active session. CUDO is required for protected administrative operations.
- **RAMFS (`fs/ramfs/ramfs.c`)**: Mounted at `/ram` (or `/` as fallback when no disk is attached).
