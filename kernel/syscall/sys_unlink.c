#include "fs/vfs.h"
#include "syscall_internal.h"

int32_t sys_unlink(uint32_t path_addr, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5)
{
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(path_addr, 1U))
    {
        return -1;
    }
    return vfs_unlink((const char *)path_addr) ? 0 : -1;
}
