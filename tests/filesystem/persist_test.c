#include "kernel/tests.h"
#include "fs/vfs.h"
#include "kernel/cudo.h"
#include "kernel/log.h"
#include "kernel/recovery.h"
#include "kernel/rootfs.h"
#include "kernel/service.h"
#include "lib/string.h"

static bool cudo_test_cb(void *arg) {
    uint32_t *flag = (uint32_t *)arg;
    *flag = 1U;
    return vfs_get_uid() == 0U;
}

bool test_persistence_and_security(void) {
    /* 1. Verify exact rootfs hierarchy */
    if (!rootfs_verify_hierarchy()) {
        klog_error("test", "Rootfs hierarchy verification failed");
        return false;
    }

    /* 2. Verify /process dynamic generation */
    vfs_dirent_t dent;
    if (!vfs_readdir("/process", 0U, &dent) || strcmp(dent.name, "status") != 0) {
        klog_error("test", "/process readdir failed");
        return false;
    }
    int pfd = vfs_open("/process/1", VFS_O_RDONLY);
    if (pfd < 0) {
        klog_error("test", "Failed to open /process/1");
        return false;
    }
    char pbuf[128];
    int32_t pn = vfs_read(pfd, pbuf, sizeof(pbuf) - 1U);
    vfs_close(pfd);
    if (pn <= 0) {
        klog_error("test", "Failed to read /process/1");
        return false;
    }

    /* 3. Verify /blackhole discard interface */
    if (blackhole_service_get_stats().discard_bytes == 0U) {
        klog_error("test", "Boot logs were not forwarded to blackhole");
        return false;
    }
    int bfd = vfs_open("/blackhole/null", VFS_O_RDWR | VFS_O_CREAT);
    if (bfd < 0) {
        klog_error("test", "Failed to open /blackhole/null");
        return false;
    }
    if (vfs_write(bfd, "discard-me", 10U) != 10) {
        vfs_close(bfd);
        return false;
    }
    char bbuf[16];
    if (vfs_read(bfd, bbuf, sizeof(bbuf)) != 0) {
        vfs_close(bfd);
        return false;
    }
    vfs_close(bfd);

    /* 4. Multi-boot persistence checks (Tests A, B, C, D, E) */
    vfs_stat_t st;
    bool is_boot2 = vfs_stat("/system/config/.persist_boot_stage", &st) &&
                    vfs_stat("/users/home/persist_test.txt", &st) &&
                    vfs_stat("/system/config/system.conf", &st);

    if (!is_boot2) {
        /* Boot 1: write persistent state */
        int fd = vfs_open("/users/home/persist_test.txt",
                          VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
        if (fd < 0 || vfs_write(fd, "cachyos-persistent-ok", 21U) != 21) {
            return false;
        }
        vfs_close(fd);

        int cfd = vfs_open("/system/config/system.conf",
                           VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
        if (cfd < 0 ||
            vfs_write(cfd, "hostname=cachyos-persisted\npersistence=enabled\n", 47U) != 47) {
            return false;
        }
        vfs_close(cfd);

        if (!recovery_create_snapshot("timesnap", NULL, 0U)) {
            return false;
        }

        /* Create two users and isolated files */
        (void)cudo_create_user(1001U, 1001U, "alice", "alicepw", false);
        (void)cudo_create_user(1002U, 1002U, "bob", "bobpw", true);

        int afd = vfs_open("/users/home/alice_secret.txt",
                           VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
        if (afd < 0) {
            return false;
        }
        (void)vfs_write(afd, "alice-only", 10U);
        vfs_close(afd);
        (void)vfs_chown("/users/home/alice_secret.txt", 1001U, 1001U);
        (void)vfs_chmod("/users/home/alice_secret.txt", 0600U);

        int b_fd = vfs_open("/users/home/bob_secret.txt",
                            VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
        if (b_fd < 0) {
            return false;
        }
        (void)vfs_write(b_fd, "bob-only", 8U);
        vfs_close(b_fd);
        (void)vfs_chown("/users/home/bob_secret.txt", 1002U, 1002U);
        (void)vfs_chmod("/users/home/bob_secret.txt", 0600U);

        int mfd = vfs_open("/system/config/.persist_boot_stage",
                           VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
        if (mfd < 0) {
            return false;
        }
        (void)vfs_write(mfd, "1", 1U);
        vfs_close(mfd);
        (void)vfs_sync("/");

        klog_ok("test", "Persistence Boot-1 state written to disk");
    } else {
        /* Boot 2: verify all state survived reboot */
        char rbuf[64];
        int fd = vfs_open("/users/home/persist_test.txt", VFS_O_RDONLY);
        if (fd < 0) {
            klog_error("test", "Test A failed: persist_test.txt missing");
            return false;
        }
        int32_t rn = vfs_read(fd, rbuf, sizeof(rbuf) - 1U);
        vfs_close(fd);
        rbuf[rn > 0 ? rn : 0] = '\0';
        if (strcmp(rbuf, "cachyos-persistent-ok") != 0) {
            klog_error("test", "Test A failed: content mismatch");
            return false;
        }

        int cfd = vfs_open("/system/config/system.conf", VFS_O_RDONLY);
        if (cfd < 0) {
            return false;
        }
        rn = vfs_read(cfd, rbuf, sizeof(rbuf) - 1U);
        vfs_close(cfd);
        rbuf[rn > 0 ? rn : 0] = '\0';
        if (strncmp(rbuf, "hostname=cachyos-persisted", 26U) != 0) {
            klog_error("test", "Test B failed: system.conf not persisted");
            return false;
        }

        if (!vfs_stat("/boot/logs/boot.log", &st) || st.size == 0U ||
            !vfs_stat("/system/logs/system.log", &st) || st.size == 0U) {
            klog_error("test", "Test C failed: logs not persisted");
            return false;
        }
        if (!vfs_stat("/boot/log/boot.log", &st) || st.size == 0U ||
            !vfs_stat("/boot/log/error.log", &st) ||
            !vfs_stat("/boot/log/warnings.log", &st)) {
            klog_error("test", "Test C failed: boot log files unavailable");
            return false;
        }

        if (!recovery_validate_snapshot("/recovery/latest/latest.snap")) {
            klog_error("test", "Test D failed: recovery snapshot invalid");
            return false;
        }

        klog_ok("test", "Tests A-D (file, config, logs, recovery) survived reboot");
    }

    /* Test E: User isolation & CUDO authorization */
    if (!cudo_user_exists("alice")) {
        (void)cudo_create_user(1001U, 1001U, "alice", "alicepw", false);
    }
    if (!cudo_user_exists("bob")) {
        (void)cudo_create_user(1002U, 1002U, "bob", "bobpw", true);
    }
    vfs_set_credentials(1001U, 1001U); /* alice */
    if (vfs_open("/users/home/bob_secret.txt", VFS_O_RDONLY) >= 0) {
        vfs_set_credentials(0U, 0U);
        klog_error("test", "Test E failed: alice accessed bob_secret.txt");
        return false;
    }
    int afd = vfs_open("/users/home/alice_secret.txt", VFS_O_RDONLY);
    if (afd < 0) {
        vfs_set_credentials(0U, 0U);
        klog_error("test", "Test E failed: alice could not read own file");
        return false;
    }
    vfs_close(afd);

    uint32_t ran = 0U;
    if (cudo_exec("alice", "alicepw", cudo_test_cb, &ran) || ran != 0U) {
        vfs_set_credentials(0U, 0U);
        klog_error("test", "CUDO failed: unauthorized user granted access");
        return false;
    }
    if (!cudo_exec("bob", "bobpw", cudo_test_cb, &ran) || ran != 1U) {
        vfs_set_credentials(0U, 0U);
        klog_error("test", "CUDO failed: authorized user denied access");
        return false;
    }
    vfs_set_credentials(0U, 0U);

    klog_ok("test", "Persistence, /process, /blackhole, CUDO & user isolation passed");
    return true;
}
