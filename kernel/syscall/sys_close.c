#include "syscall_internal.h"
#include "fs/vfs.h"

int32_t sys_close(uint32_t fd, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    return vfs_close((int)fd);
}
