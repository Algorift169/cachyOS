#ifndef KERNEL_RECOVERY_H
#define KERNEL_RECOVERY_H

#include <stdbool.h>
#include <stdint.h>

#define RECOVERY_MAGIC 0x52454356U /* "RECV" */

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t timestamp_tick;
    uint32_t sys_conf_len;
    uint32_t boot_conf_len;
    uint32_t checksum;
    char sys_conf[256];
    char boot_conf[256];
} recovery_snapshot_t;

bool recovery_init(void);
bool recovery_create_snapshot(const char *tag, char *out_path,
                              uint32_t out_path_size);
bool recovery_validate_snapshot(const char *path);
bool recovery_restore_snapshot(const char *path, bool restore_users_authorized);
bool backtrack_record_change(const char *description);

#endif /* KERNEL_RECOVERY_H */
