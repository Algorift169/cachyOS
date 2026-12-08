#include "kernel/panic.h"
#include "arch/x86/io.h"
#include "drivers/serial.h"
#include "drivers/vga.h"
#include "kernel/log.h"
#include "lib/format.h"
#include <stdarg.h>

__attribute__((noreturn)) void kernel_panic(const char *file, uint32_t line, const char *fmt, ...)
{
    cpu_cli();

    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    klog_error("panic", "%s:%u: %s", file, line, msg);

    vga_set_color(VGA_COLOR_WHITE, VGA_COLOR_RED);
    vga_write("\n=== KERNEL PANIC ===\n");
    vga_printf("Location: %s:%u\n", file, line);
    vga_printf("Reason  : %s\n", msg);
    vga_write("System halted.\n");

    serial_write("\n=== KERNEL PANIC ===\n");
    serial_printf("Location: %s:%u\n", file, line);
    serial_printf("Reason  : %s\n", msg);
    serial_write("System halted.\n");

    for (;;)
    {
        cpu_cli();
        cpu_hlt();
    }
}
