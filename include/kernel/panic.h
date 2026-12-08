#ifndef KERNEL_PANIC_H
#define KERNEL_PANIC_H

#include <stdint.h>

__attribute__((noreturn)) void kernel_panic(const char *file, uint32_t line, const char *fmt, ...);

#define PANIC(...) kernel_panic(__FILE__, __LINE__, __VA_ARGS__)

#define KASSERT(cond)                                                                              \
    do                                                                                             \
    {                                                                                              \
        if (!(cond))                                                                               \
        {                                                                                          \
            kernel_panic(__FILE__, __LINE__, "Assertion failed: %s", #cond);                       \
        }                                                                                          \
    } while (0)

#endif /* KERNEL_PANIC_H */
