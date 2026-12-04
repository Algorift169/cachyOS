# System Call Interface (`int 0x80`)

## Register ABI (32-bit x86)

System calls are invoked via `int $0x80` (`IDT_USER_INT_GATE`, vector `0x80`).

- `EAX`: System call number
- `EBX`: Argument 1
- `ECX`: Argument 2
- `EDX`: Argument 3
- `ESI`: Argument 4
- `EDI`: Argument 5
- Return value: `EAX` (`-1` on error / invalid syscall / invalid pointer)

## Implemented System Calls (`kernel/syscall/syscall.c`)

| Number | Name | Signature |
| :--- | :--- | :--- |
| `0` | `sys_exit` | `(int status)` |
| `1` | `sys_write` | `(int fd, const void *buf, uint32_t count)` |
| `2` | `sys_read` | `(int fd, void *buf, uint32_t count)` |
| `3` | `sys_open` | `(const char *path, uint32_t flags)` |
| `4` | `sys_close` | `(int fd)` |
| `5` | `sys_seek` | `(int fd, int32_t offset, int whence)` |
| `6` | `sys_stat` | `(const char *path, vfs_stat_t *st)` |
| `7` | `sys_getpid` | `(void)` |
| `8` | `sys_gettime` | `(void)` |
| `9` | `sys_mkdir` | `(const char *path)` |
| `10` | `sys_unlink` | `(const char *path)` |

## Security & Ring 3 Readiness

Currently all execution runs in Ring 0; `int 0x80` is tested in kernel context. `syscall_validate_ptr()` checks for `NULL`, address overflow, and page presence via `vmm_get_physical_address()`. When Ring 3 user processes are added, `syscall_validate_ptr()` will additionally enforce user-space address bounds and `VMM_USER` page permissions.
