#include "syscall_internal.h"
#include "fs/vfs.h"

int32_t sys_stat(uint32_t path_addr,uint32_t st_addr, uint32_t a3, uint32_t a4, uint32_t a5) 
{
    (void)a3;
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(path_addr, 1U) ||
        !syscall_validate_ptr(st_addr, sizeof(vfs_stat_t))) {
        return -1;
    }
    return vfs_stat((const char *)path_addr, (vfs_stat_t *)st_addr) ? 0 : -1;
}
