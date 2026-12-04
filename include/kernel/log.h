#ifndef KERNEL_LOG_H
#define KERNEL_LOG_H

#include <stdarg.h>

typedef enum {
    KLOG_INFO = 0,
    KLOG_OK = 1,
    KLOG_WARN = 2,
    KLOG_ERROR = 3,
} klog_level_t;

void kprintf(const char *fmt, ...);
void klog(klog_level_t level, const char *subsystem, const char *fmt, ...);
void kernel_log_enable_persistence(void);
void kernel_log_stop_screen(void);

#define klog_info(sub, ...)  klog(KLOG_INFO, (sub), __VA_ARGS__)
#define klog_ok(sub, ...)    klog(KLOG_OK, (sub), __VA_ARGS__)
#define klog_warn(sub, ...)  klog(KLOG_WARN, (sub), __VA_ARGS__)
#define klog_error(sub, ...) klog(KLOG_ERROR, (sub), __VA_ARGS__)

#endif /* KERNEL_LOG_H */
