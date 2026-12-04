#include "kernel/log.h"
#include "drivers/serial.h"
#include "drivers/vga.h"
#include "lib/format.h"

void kprintf(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    vga_write(buf);
    serial_write(buf);
}

void klog(klog_level_t level, const char *subsystem, const char *fmt, ...) {
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    uint8_t prev_color = vga_get_color();
    const char *tag = "INFO";
    vga_color_t tag_color = VGA_COLOR_LIGHT_CYAN;

    switch (level) {
    case KLOG_OK:
        tag = " OK ";
        tag_color = VGA_COLOR_LIGHT_GREEN;
        break;
    case KLOG_WARN:
        tag = "WARN";
        tag_color = VGA_COLOR_YELLOW;
        break;
    case KLOG_ERROR:
        tag = "ERR ";
        tag_color = VGA_COLOR_LIGHT_RED;
        break;
    case KLOG_INFO:
    default:
        tag = "INFO";
        tag_color = VGA_COLOR_LIGHT_CYAN;
        break;
    }

    vga_write("[");
    vga_set_color(tag_color, VGA_COLOR_BLACK);
    vga_write(tag);
    vga_set_raw_color(prev_color);
    vga_printf("] %-8s: %s\n", subsystem, msg);

    serial_printf("[%s] %-8s: %s\n", tag, subsystem, msg);
}
