#include "fs/vfs.h"
#include "syscall_internal.h"

int32_t sys_open(uint32_t path_addr, uint32_t flags, uint32_t a3, uint32_t a4, uint32_t a5)
{
    (void)a3;
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(path_addr, 1U))
    {
        return -1;
    }
    return vfs_open((const char *)path_addr, flags);
}
