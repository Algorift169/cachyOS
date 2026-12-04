#ifndef KERNEL_SYSCALL_H
#define KERNEL_SYSCALL_H

#include "fs/vfs.h"
#include <stdint.h>

#define SYSCALL_VECTOR 0x80U

#define SYS_EXIT    0U
#define SYS_WRITE   1U
#define SYS_READ    2U
#define SYS_OPEN    3U
#define SYS_CLOSE   4U
#define SYS_SEEK    5U
#define SYS_STAT    6U
#define SYS_GETPID  7U
#define SYS_GETTIME 8U
#define SYS_MKDIR   9U
#define SYS_UNLINK  10U
#define SYS_MAX     11U

void syscall_init(void);

static inline int32_t syscall_invoke(uint32_t num, uint32_t a1, uint32_t a2,
                                     uint32_t a3) {
    int32_t ret;
    __asm__ volatile("int $0x80"
                     : "=a"(ret)
                     : "a"(num), "b"(a1), "c"(a2), "d"(a3)
                     : "memory");
    return ret;
}

#endif /* KERNEL_SYSCALL_H */
