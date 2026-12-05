#include "syscall_internal.h"
#include "kernel/process.h"


//a1 = pid, a2 = a3 = a4 = a5 = unused
int32_t sys_getpid(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    return (int32_t)process_get_pid();
}
