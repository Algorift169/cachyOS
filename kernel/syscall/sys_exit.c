#include "kernel/process.h"
#include "syscall_internal.h"

int32_t sys_exit(uint32_t status, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5)
{
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    process_exit((int32_t)status);
    return 0;
}
