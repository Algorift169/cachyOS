#include "drivers/timer.h"
#include "fs/vfs.h"
#include "kernel/log.h"
#include "kernel/rootfs.h"
#include "lib/format.h"
#include "lib/string.h"

static bool ensure_dir(const char *path)
{
    vfs_stat_t st;
    if (vfs_stat(path, &st))
    {
        if (st.type == VFS_TYPE_DIR)
        {
            return true;
        }
        if (st.type != VFS_TYPE_FILE)
        {
            return false;
        }

        char backup[VFS_MAX_PATH];
        bool backup_available = false;
        for (uint32_t suffix = 0U; suffix < 100U; suffix++)
        {
            int n = (suffix == 0U) ? snprintf(backup, sizeof(backup), "%s.legacy", path)
                                   : snprintf(backup, sizeof(backup), "%s.legacy.%u", path, suffix);
            if (n < 0 || (size_t)n >= sizeof(backup))
            {
                return false;
            }
            if (!vfs_stat(backup, &st))
            {
                backup_available = true;
                break;
            }
        }
        if (!backup_available)
        {
            return false;
        }

        int src_fd = vfs_open(path, VFS_O_RDONLY);
        if (src_fd < 0)
        {
            return false;
        }
        int dst_fd = vfs_open(backup, VFS_O_WRONLY | VFS_O_CREAT);
        if (dst_fd < 0)
        {
            vfs_close(src_fd);
            return false;
        }

        uint8_t buffer[256];
        uint32_t copied = 0U;
        bool copy_ok = true;
        while (copied < st.size)
        {
            uint32_t chunk = st.size - copied;
            if (chunk > sizeof(buffer))
            {
                chunk = sizeof(buffer);
            }
            int32_t bytes_read = vfs_read(src_fd, buffer, chunk);
            if (bytes_read <= 0 || vfs_write(dst_fd, buffer, (uint32_t)bytes_read) != bytes_read)
            {
                copy_ok = false;
                break;
            }
            copied += (uint32_t)bytes_read;
        }
        vfs_close(src_fd);
        vfs_close(dst_fd);
        if (!copy_ok || copied != st.size)
        {
            (void)vfs_unlink(backup);
            return false;
        }
        if (!vfs_unlink(path))
        {
            return false;
        }
        return vfs_mkdir(path);
    }
    return vfs_mkdir(path);
}

static bool ensure_file_default(const char *path, const char *default_content, uint32_t mode)
{
    vfs_stat_t st;
    if (vfs_stat(path, &st))
    {
        return true; /* Preserve existing persistent file */
    }
    int fd = vfs_open(path, VFS_O_WRONLY | VFS_O_CREAT);
    if (fd < 0)
    {
        return false;
    }
    if (default_content != NULL && default_content[0] != '\0')
    {
        size_t len = strlen(default_content);
        if (vfs_write(fd, default_content, (uint32_t)len) != (int32_t)len)
        {
            vfs_close(fd);
            return false;
        }
    }
    vfs_close(fd);
    (void)vfs_chmod(path, mode);
    return true;
}

static bool truncate_file(const char *path)
{
    int fd = vfs_open(path, VFS_O_WRONLY | VFS_O_TRUNC);
    if (fd < 0)
    {
        return false;
    }
    (void)vfs_close(fd);
    return true;
}

void rootfs_append_log(const char *path, const char *line)
{
    if (path == NULL || line == NULL)
    {
        return;
    }
    vfs_stat_t st;
    if (vfs_stat(path, &st) && st.size >= 32768U)
    {
        (void)truncate_file(path);
    }
    int fd = vfs_open(path, VFS_O_WRONLY | VFS_O_CREAT | VFS_O_APPEND);
    if (fd < 0)
    {
        return;
    }
    char buf[544];
    int n = snprintf(buf, sizeof(buf), "[%u] %s\n", (uint32_t)timer_get_ticks(), line);
    if (n > 0)
    {
        uint32_t len = (uint32_t)n;
        if (len >= sizeof(buf))
        {
            len = sizeof(buf) - 1U;
        }
        (void)vfs_write(fd, buf, len);
    }
    vfs_close(fd);
    (void)vfs_sync(path);
}

static const char *const REQUIRED_DIRS[] = {
    "/boot",
    "/boot/config",
    "/boot/log",
    "/boot/logs",
    "/boot/kernel",
    "/system",
    "/system/core",
    "/system/drivers",
    "/system/libraries",
    "/system/services",
    "/system/services/auth",
    "/system/services/auth/guests",
    "/system/services/init",
    "/system/services/auth",
    "/system/services/manager",
    "/system/config",
    "/system/logs",
    "/cudo",
    "/cudo/system",
    "/cudo/boot",
    "/cudo/blackhole",
    "/blackhole",
    "/cudo/config",
    "/recovery",
    "/recovery/default",
    "/recovery/latest",
    "/recovery/timesnaps",
    "/users",
    "/users/home",
    "/users/home/Desktop",
    "/users/home/Recycle",
    "/users/home/Apps",
    "/users/home/Apps/ced",
    "/users/home/CMD",
    "/users/Apps",
    "/users/Apps/ced",
    "/users/Apps/ced/app",
    "/users/Apps/ced/app/config",
    "/users/Apps/ced/app/metadata",
    "/users/Apps/ced/logs",
    "/users/Apps/ced/recovery",
    "/users/Apps/ced/recovery/unsaved",
    "/users/Apps/ced/recovery/sessions",
    "/users/Apps/ced/cache",
    "/backtrack",
};

bool rootfs_init_hierarchy(void)
{
    uint32_t dir_count = (uint32_t)(sizeof(REQUIRED_DIRS) / sizeof(REQUIRED_DIRS[0]));
    for (uint32_t i = 0; i < dir_count; i++)
    {
        if (!ensure_dir(REQUIRED_DIRS[i]))
        {
            klog_error("rootfs", "Failed to create directory '%s'", REQUIRED_DIRS[i]);
            return false;
        }
    }

    /* /boot/config and persistent boot logs */
    if (!ensure_file_default("/boot/config/boot.conf", "root=hda\nfs=cfs\nmode=persistent\n",
                             0644U) ||
        !ensure_file_default("/boot/config/kernel.conf", "arch=i386\ntimer_hz=100\nsched=rr\n",
                             0644U) ||
        !ensure_file_default("/boot/config/bootloader.conf", "loader=grub2-multiboot2\ntimeout=3\n",
                             0644U) ||
        !ensure_file_default("/boot/logs/boot.log", "", 0644U) ||
        !ensure_file_default("/boot/logs/error.log", "", 0644U) ||
        !ensure_file_default("/boot/logs/warnings.log", "", 0644U) ||
        !ensure_file_default("/boot/log/boot.log", "", 0644U) ||
        !ensure_file_default("/boot/log/error.log", "", 0644U) ||
        !ensure_file_default("/boot/log/warnings.log", "", 0644U))
    {
        return false;
    }
    if (!truncate_file("/boot/log/boot.log") || !truncate_file("/boot/log/error.log") ||
        !truncate_file("/boot/log/warnings.log"))
    {
        return false;
    }

    /* /system/core interfaces & /system/config */
    if (!ensure_file_default("/system/core/cpu.core",
                             "subsystem=cpu\narch=x86_32\ngdt=active\nidt=active\n", 0644U) ||
        !ensure_file_default("/system/core/memory.core",
                             "subsystem=memory\npmm=bitmap\nvmm=paging32\nheap=linked\n", 0644U) ||
        !ensure_file_default("/system/core/process.core",
                             "subsystem=process\nmax_procs=32\nstack_size=16384\n", 0644U) ||
        !ensure_file_default("/system/core/scheduler.core",
                             "subsystem=scheduler\ndefault_policy=round_robin\n", 0644U) ||
        !ensure_file_default("/system/core/storage.core",
                             "subsystem=storage\ndriver=ata_pio\nroot_fs=cfs\n", 0644U) ||
        !ensure_file_default("/system/config/system.conf",
                             "hostname=cachyos\npersistence=enabled\n", 0644U) ||
        !ensure_file_default("/system/logs/system.log", "", 0644U))
    {
        return false;
    }

    if (!ensure_file_default("/users/Apps/ced/app/config/ced.conf",
                             "tab_width=4\nline_numbers=true\nencoding=utf-8\n", 0644U) ||
        !ensure_file_default("/users/Apps/ced/app/metadata/app.info",
                             "NAME=Cachy Editor\nCOMMAND=ced\nVERSION=1.0.0\nCATEGORY=Text "
                             "Editor\nDESCRIPTION=Native CachyOS terminal text editor\n",
                             0644U) ||
        !ensure_file_default("/users/Apps/ced/logs/ced.log", "", 0644U) ||
        !ensure_file_default("/users/Apps/ced/logs/errors.log", "", 0644U) ||
        !ensure_file_default("/users/Apps/ced/logs/warnings.log", "", 0644U) ||
        !ensure_file_default("/users/Apps/ced/logs/kernel.log", "", 0644U) ||
        !ensure_file_default("/users/home/Apps/ced/app.log", "", 0644U) ||
        !ensure_file_default("/users/home/Apps/ced/os.msg", "", 0644U))
    {
        return false;
    }

    /* Mount virtual /process and /blackhole over their directories */
    if (!vfs_mount("procfs", "/process", NULL))
    {
        klog_error("rootfs", "Failed to mount /process");
        return false;
    }
    if (!vfs_mount("blackhole", "/blackhole", NULL))
    {
        klog_error("rootfs", "Failed to mount /blackhole");
        return false;
    }

    rootfs_append_log("/boot/logs/boot.log",
                      "Boot sequence: persistent rootfs mounted and verified");
    rootfs_append_log("/system/logs/system.log", "System initialization: core subsystems online");
    (void)vfs_sync("/");

    klog_ok("rootfs", "Verified persistent root hierarchy (%u directories)", dir_count);
    return true;
}

bool rootfs_verify_hierarchy(void)
{
    uint32_t dir_count = (uint32_t)(sizeof(REQUIRED_DIRS) / sizeof(REQUIRED_DIRS[0]));
    vfs_stat_t st;
    for (uint32_t i = 0; i < dir_count; i++)
    {
        if (!vfs_stat(REQUIRED_DIRS[i], &st) || st.type != VFS_TYPE_DIR)
        {
            klog_error("rootfs", "Missing dir: %s", REQUIRED_DIRS[i]);
            return false;
        }
    }
    return true;
}
