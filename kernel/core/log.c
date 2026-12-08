#include "kernel/log.h"
#include "drivers/serial.h"
#include "drivers/vga.h"
#include "fs/vfs.h"
#include "kernel/rootfs.h"
#include "lib/format.h"
#include "lib/string.h"

#define EARLY_LOG_CAPACITY 128U
#define LOG_LINE_SIZE 512U

typedef struct
{
    klog_level_t level;
    char line[LOG_LINE_SIZE];
} early_log_entry_t;

static early_log_entry_t early_logs[EARLY_LOG_CAPACITY];
static uint32_t early_log_count;
static bool log_storage_ready;
static bool screen_logging = true;

static void send_to_blackhole(const char *line)
{
    int fd = vfs_open("/blackhole/boot-output", VFS_O_WRONLY);
    if (fd < 0)
    {
        return;
    }
    (void)vfs_write(fd, line, (uint32_t)strlen(line));
    (void)vfs_write(fd, "\n", 1U);
    (void)vfs_close(fd);
}

static void persist_log(klog_level_t level, const char *line)
{
    rootfs_append_log("/boot/log/boot.log", line);
    if (level == KLOG_ERROR)
    {
        rootfs_append_log("/boot/log/error.log", line);
    }
    else if (level == KLOG_WARN)
    {
        rootfs_append_log("/boot/log/warnings.log", line);
    }
    (void)vfs_sync("/");
    send_to_blackhole(line);
}

static void record_log(klog_level_t level, const char *line)
{
    if (log_storage_ready)
    {
        persist_log(level, line);
    }
    else if (early_log_count < EARLY_LOG_CAPACITY)
    {
        early_logs[early_log_count].level = level;
        strncpy(early_logs[early_log_count].line, line, LOG_LINE_SIZE - 1U);
        early_logs[early_log_count].line[LOG_LINE_SIZE - 1U] = '\0';
        early_log_count++;
    }
}

void kernel_log_enable_persistence(void)
{
    log_storage_ready = true;
    for (uint32_t i = 0; i < early_log_count; i++)
    {
        persist_log(early_logs[i].level, early_logs[i].line);
    }
    early_log_count = 0U;
}

void kernel_log_stop_screen(void)
{
    screen_logging = false;
}

void kprintf(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    vga_write(buf);
    serial_write(buf);
}

void klog(klog_level_t level, const char *subsystem, const char *fmt, ...)
{
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    const char *tag = "INFO";
    vga_color_t tag_color = VGA_COLOR_LIGHT_CYAN;

    switch (level)
    {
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
        break;
    }

    char line[LOG_LINE_SIZE];
    snprintf(line, sizeof(line), "[%s] %-8s: %s", tag, subsystem != NULL ? subsystem : "kernel",
             msg);
    if (screen_logging)
    {
        uint8_t prev_color = vga_get_color();
        vga_write("[");
        vga_set_color(tag_color, VGA_COLOR_BLACK);
        vga_write(tag);
        vga_set_raw_color(prev_color);
        vga_printf("] %-8s: %s\n", subsystem != NULL ? subsystem : "kernel", msg);
    }
    serial_write(line);
    serial_write("\n");
    record_log(level, line);
}
