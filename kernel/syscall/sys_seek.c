#include "fs/vfs.h"
#include "syscall_internal.h"

int32_t sys_seek(uint32_t fd, uint32_t offset, uint32_t whence, uint32_t a4, uint32_t a5)
{
    (void)a4;
    (void)a5;
    return vfs_seek((int)fd, (int32_t)offset, (int)whence);
}
