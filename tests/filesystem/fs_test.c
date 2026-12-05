#include "kernel/tests.h"
#include "drivers/blkdev.h"
#include "fs/vfs.h"
#include "kernel/log.h"
#include "kernel/panic.h"
#include "kernel/syscall.h"
#include "lib/string.h"

bool test_filesystem_and_syscalls(void) {
    char buf[128];

    /* 1. Verify RAMFS */
    const char *ram_path = blkdev_find("hda") ? "/ram/ramtest.txt" : "/ramtest.txt";
    int rfd = vfs_open(ram_path, VFS_O_CREAT | VFS_O_RDWR | VFS_O_TRUNC);
    KASSERT(rfd >= 0);
    KASSERT(vfs_write(rfd, "RAMFS_DATA", 10) == 10);
    KASSERT(vfs_seek(rfd, 0, VFS_SEEK_SET) == 0);
    memset(buf, 0, sizeof(buf));
    KASSERT(vfs_read(rfd, buf, 10) == 10);
    KASSERT(strcmp(buf, "RAMFS_DATA") == 0);
    KASSERT(vfs_close(rfd) == 0);
    KASSERT(vfs_unlink(ram_path));
    klog_ok("test", "VFS + RAMFS read/write/seek/unlink passed");

    /* 2. Verify CFS if hda is attached */
    if (blkdev_find("hda") != NULL) {
        int hfd = vfs_open("/hello.txt", VFS_O_RDONLY);
        KASSERT(hfd >= 0);
        memset(buf, 0, sizeof(buf));
        int32_t hn = vfs_read(hfd, buf, sizeof(buf) - 1U);
        KASSERT(hn > 0);
        vfs_close(hfd);

        vfs_stat_t st;
        KASSERT(vfs_stat("/hello.txt", &st));
        KASSERT(st.type == VFS_TYPE_FILE && st.size >= (uint32_t)hn);

        KASSERT(vfs_mkdir("/testdir"));
        int cfd = vfs_open("/testdir/data.bin", VFS_O_CREAT | VFS_O_RDWR);
        KASSERT(cfd >= 0);
        KASSERT(vfs_write(cfd, "CFS_OK", 6) == 6);
        vfs_close(cfd);

        vfs_dirent_t de;
        KASSERT(vfs_readdir("/testdir", 0, &de));
        KASSERT(strcmp(de.name, "data.bin") == 0);

        KASSERT(vfs_unlink("/testdir/data.bin"));
        KASSERT(vfs_unlink("/testdir"));
        klog_ok("test", "CFS + ATA PIO read/mkdir/create/write/readdir/stat/unlink passed");
    }

    /* 3. Verify int 0x80 System Call Dispatcher */
    int32_t pid = syscall_invoke(SYS_GETPID, 0, 0, 0);
    int32_t uptime = syscall_invoke(SYS_GETTIME, 0, 0, 0);
    int32_t invalid = syscall_invoke(0xFFU, 0, 0, 0);
    int32_t null_wr = syscall_invoke(SYS_WRITE, 1U, 0U, 5U);
    KASSERT(pid == 1);
    KASSERT(uptime >= 0);
    KASSERT(invalid == -1);
    KASSERT(null_wr == -1);

    const char *sc_file = blkdev_find("hda") ? "/sc_test.txt" : "/ram_sc.txt";
    int32_t sfd = syscall_invoke(SYS_OPEN, (uint32_t)sc_file,
                                 VFS_O_CREAT | VFS_O_RDWR | VFS_O_TRUNC, 0);
    KASSERT(sfd >= 0);
    KASSERT(syscall_invoke(SYS_WRITE, (uint32_t)sfd, (uint32_t)"SYS80", 5U) == 5);
    KASSERT(syscall_invoke(SYS_SEEK, (uint32_t)sfd, 0U, VFS_SEEK_SET) == 0);
    memset(buf, 0, sizeof(buf));
    KASSERT(syscall_invoke(SYS_READ, (uint32_t)sfd, (uint32_t)buf, 5U) == 5);
    KASSERT(strcmp(buf, "SYS80") == 0);
    KASSERT(syscall_invoke(SYS_CLOSE, (uint32_t)sfd, 0, 0) == 0);
    KASSERT(syscall_invoke(SYS_UNLINK, (uint32_t)sc_file, 0, 0) == 0);
    klog_ok("test", "Syscall int 0x80 (getpid/gettime/open/write/seek/read/close/unlink) passed");

    return true;
}
