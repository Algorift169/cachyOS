#include "syscall_internal.h"
#include "drivers/timer.h"

int32_t sys_gettime(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                    uint32_t a5) {
    (void)a1;
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;
    return (int32_t)timer_get_uptime_ms();
}
