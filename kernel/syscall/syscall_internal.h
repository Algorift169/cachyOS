#ifndef KERNEL_SYSCALL_INTERNAL_H
#define KERNEL_SYSCALL_INTERNAL_H

#include "kernel/syscall.h"
#include <stdbool.h>

typedef int32_t (*syscall_fn_t)(uint32_t a1, uint32_t a2, uint32_t a3,
                                uint32_t a4, uint32_t a5);

bool syscall_validate_ptr(uint32_t addr, uint32_t len);

int32_t sys_exit(uint32_t status, uint32_t a2, uint32_t a3, uint32_t a4,
                 uint32_t a5);
int32_t sys_write(uint32_t fd, uint32_t buf_addr, uint32_t count, uint32_t a4,
                  uint32_t a5);
int32_t sys_read(uint32_t fd, uint32_t buf_addr, uint32_t count, uint32_t a4,
                 uint32_t a5);
int32_t sys_open(uint32_t path_addr, uint32_t flags, uint32_t a3, uint32_t a4,
                 uint32_t a5);
int32_t sys_close(uint32_t fd, uint32_t a2, uint32_t a3, uint32_t a4,
                  uint32_t a5);
int32_t sys_seek(uint32_t fd, uint32_t offset, uint32_t whence, uint32_t a4,
                 uint32_t a5);
int32_t sys_stat(uint32_t path_addr, uint32_t st_addr, uint32_t a3,
                 uint32_t a4, uint32_t a5);
int32_t sys_getpid(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                   uint32_t a5);
int32_t sys_gettime(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                    uint32_t a5);
int32_t sys_mkdir(uint32_t path_addr, uint32_t a2, uint32_t a3, uint32_t a4,
                  uint32_t a5);
int32_t sys_unlink(uint32_t path_addr, uint32_t a2, uint32_t a3, uint32_t a4,
                   uint32_t a5);

#endif /* KERNEL_SYSCALL_INTERNAL_H */
