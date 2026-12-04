#include "kernel/recovery.h"
#include "drivers/timer.h"
#include "fs/vfs.h"
#include "kernel/log.h"
#include "kernel/rootfs.h"
#include "lib/format.h"
#include "lib/string.h"

#define RECOVERY_DEFAULT_SNAP "/recovery/default/default.snap"
#define RECOVERY_LATEST_SNAP  "/recovery/latest/latest.snap"
#define RECOVERY_LOG          "/recovery/recovery.log"
#define BACKTRACK_HISTORY     "/backtrack/history.log"

static uint32_t snap_checksum(const recovery_snapshot_t *s) {
    const uint8_t *b = (const uint8_t *)s;
    uint32_t h = 2166136261U;
    /* Hash magic, timestamp_tick, sys_conf_len, boot_conf_len */
    for (uint32_t i = 0; i < 16U; i++) {
        h ^= b[i];
        h *= 16777619U;
    }
    for (uint32_t i = 0; i < s->sys_conf_len && i < sizeof(s->sys_conf); i++) {
        h ^= (uint8_t)s->sys_conf[i];
        h *= 16777619U;
    }
    for (uint32_t i = 0; i < s->boot_conf_len && i < sizeof(s->boot_conf); i++) {
        h ^= (uint8_t)s->boot_conf[i];
        h *= 16777619U;
    }
    return h;
}

static uint32_t read_file_str(const char *path, char *buf, uint32_t max_len) {
    int fd = vfs_open(path, VFS_O_RDONLY);
    if (fd < 0) {
        return 0U;
    }
    int32_t n = vfs_read(fd, buf, max_len - 1U);
    vfs_close(fd);
    if (n <= 0) {
        return 0U;
    }
    buf[n] = '\0';
    return (uint32_t)n;
}

static bool write_snap_file(const char *path, const recovery_snapshot_t *snap) {
    int fd = vfs_open(path, VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
    if (fd < 0) {
        return false;
    }
    int32_t w = vfs_write(fd, snap, sizeof(*snap));
    vfs_close(fd);
    if (w != (int32_t)sizeof(*snap)) {
        return false;
    }
    (void)vfs_sync(path);
    return true;
}

bool recovery_init(void) {
    vfs_stat_t st;
    if (!vfs_stat(RECOVERY_DEFAULT_SNAP, &st)) {
        (void)recovery_create_snapshot("default", NULL, 0U);
    }
    rootfs_append_log(RECOVERY_LOG, "Recovery subsystem initialized");
    klog_ok("recovery", "Recovery & backtrack subsystems ready");
    return true;
}

bool recovery_create_snapshot(const char *tag, char *out_path,
                              uint32_t out_path_size) {
    recovery_snapshot_t snap;
    memset(&snap, 0, sizeof(snap));
    snap.magic = RECOVERY_MAGIC;
    snap.timestamp_tick = (uint32_t)timer_get_ticks();
    snap.sys_conf_len = read_file_str("/system/config/system.conf",
                                      snap.sys_conf, sizeof(snap.sys_conf));
    snap.boot_conf_len = read_file_str("/boot/config/boot.conf",
                                       snap.boot_conf, sizeof(snap.boot_conf));
    snap.checksum = snap_checksum(&snap);

    char path[128];
    if (tag != NULL && strcmp(tag, "default") == 0) {
        strncpy(path, RECOVERY_DEFAULT_SNAP, sizeof(path) - 1U);
    } else {
        snprintf(path, sizeof(path), "/recovery/timesnaps/snap_%u.dat",
                 snap.timestamp_tick);
    }
    path[sizeof(path) - 1U] = '\0';

    if (!write_snap_file(path, &snap)) {
        return false;
    }
    (void)write_snap_file(RECOVERY_LATEST_SNAP, &snap);

    if (out_path != NULL && out_path_size > 0U) {
        strncpy(out_path, path, out_path_size - 1U);
        out_path[out_path_size - 1U] = '\0';
    }

    char msg[160];
    snprintf(msg, sizeof(msg), "Created snapshot '%s'", path);
    rootfs_append_log(RECOVERY_LOG, msg);
    (void)backtrack_record_change(msg);
    return true;
}

bool recovery_validate_snapshot(const char *path) {
    int fd = vfs_open(path, VFS_O_RDONLY);
    if (fd < 0) {
        return false;
    }
    recovery_snapshot_t snap;
    int32_t n = vfs_read(fd, &snap, sizeof(snap));
    vfs_close(fd);
    if (n != (int32_t)sizeof(snap)) {
        return false;
    }
    if (snap.magic != RECOVERY_MAGIC) {
        return false;
    }
    return snap.checksum == snap_checksum(&snap);
}

bool recovery_restore_snapshot(const char *path, bool restore_users_authorized) {
    (void)restore_users_authorized; /* User data under /users/ is never touched */
    if (!recovery_validate_snapshot(path)) {
        rootfs_append_log(RECOVERY_LOG, "Restore failed: invalid snapshot");
        return false;
    }
    int fd = vfs_open(path, VFS_O_RDONLY);
    if (fd < 0) {
        return false;
    }
    recovery_snapshot_t snap;
    (void)vfs_read(fd, &snap, sizeof(snap));
    vfs_close(fd);

    if (snap.sys_conf_len > 0U) {
        int sfd = vfs_open("/system/config/system.conf",
                           VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
        if (sfd >= 0) {
            (void)vfs_write(sfd, snap.sys_conf, snap.sys_conf_len);
            vfs_close(sfd);
        }
    }
    if (snap.boot_conf_len > 0U) {
        int bfd = vfs_open("/boot/config/boot.conf",
                           VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
        if (bfd >= 0) {
            (void)vfs_write(bfd, snap.boot_conf, snap.boot_conf_len);
            vfs_close(bfd);
        }
    }
    (void)vfs_sync("/");
    rootfs_append_log(RECOVERY_LOG, "Restored system configuration snapshot");
    (void)backtrack_record_change("Restored snapshot");
    return true;
}

bool backtrack_record_change(const char *description) {
    if (description == NULL) {
        return false;
    }
    rootfs_append_log(BACKTRACK_HISTORY, description);
    return true;
}
