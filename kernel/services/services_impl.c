#include "arch/x86/io.h"
#include "cmd/shell.h"
#include "console/console.h"
#include "drivers/blkdev.h"
#include "drivers/timer.h"
#include "fs/vfs.h"
#include "kernel/auth.h"
#include "kernel/cudo_auth.h"
#include "kernel/log.h"
#include "kernel/process.h"
#include "kernel/recovery.h"
#include "kernel/rootfs.h"
#include "kernel/service.h"
#include "lib/format.h"
#include "lib/string.h"
#include "mm/pmm.h"

static blackhole_stats_t bh_stats = {0ULL, 0ULL, false};
static io_stats_t io_stats = {0ULL, 0ULL, 0ULL};

void blackhole_service_record(uint32_t bytes)
{
    bh_stats.discard_ops++;
    bh_stats.discard_bytes += bytes;
}

blackhole_stats_t blackhole_service_get_stats(void)
{
    return bh_stats;
}

void iod_record_io(bool is_error)
{
    io_stats.io_requests++;
    if (is_error)
    {
        io_stats.io_errors++;
    }
}

void iod_record_kbd(void)
{
    io_stats.kbd_events++;
}

io_stats_t iod_get_stats(void)
{
    return io_stats;
}

bool netd_is_available(void)
{
    return false; /* No NIC driver present yet */
}

static void svc_initd_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    for (;;)
    {
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
        self->state = SVC_RUNNING;
        services_supervise();
        self->events_handled++;
    }
}

static void svc_logd_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    for (;;)
    {
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
        self->state = SVC_RUNNING;
        self->events_handled++;
    }
}

static void svc_devmgr_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    for (;;)
    {
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
        self->state = SVC_RUNNING;
        (void)blkdev_find("hda");
        self->events_handled++;
    }
}

static void svc_iod_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    for (;;)
    {
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
        self->state = SVC_RUNNING;
        self->events_handled++;
    }
}

static void svc_storaged_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    for (;;)
    {
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
        self->state = SVC_RUNNING;
        (void)blkdev_find("hda");
        self->events_handled++;
    }
}

static void svc_memd_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    for (;;)
    {
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
        self->state = SVC_RUNNING;
        (void)pmm_get_free_memory();
        self->events_handled++;
    }
}

static void svc_consoled_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    for (;;)
    {
        self->state = SVC_RUNNING;
        shell_poll();
        self->events_handled++;
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
    }
}

static void svc_authd_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    for (;;)
    {
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
        self->state = SVC_RUNNING;
        (void)auth_init();
        self->events_handled++;
    }
}

static void svc_cudod_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    for (;;)
    {
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
        self->state = SVC_RUNNING;
        self->events_handled++;
    }
}

static void svc_blackholed_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    vfs_stat_t st;
    bh_stats.interface_ok = vfs_stat("/blackhole", &st);
    if (!vfs_stat("/cudo/blackhole/blackhole.conf", &st))
    {
        int fd = vfs_open("/cudo/blackhole/blackhole.conf", VFS_O_WRONLY | VFS_O_CREAT);
        if (fd >= 0)
        {
            const char *cfg = "owner=root\nmode=discard\n";
            (void)vfs_write(fd, cfg, (uint32_t)strlen(cfg));
            vfs_close(fd);
        }
    }
    rootfs_append_log("/system/logs/blackhole.log", "blackholed started under root (uid=0)");

    for (;;)
    {
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
        self->state = SVC_RUNNING;
        bh_stats.interface_ok = vfs_stat("/blackhole", &st);
        self->events_handled = bh_stats.discard_ops;
    }
}

static void svc_recoveryd_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    for (;;)
    {
        self->state = SVC_BLOCKED;
        process_yield();
        cpu_hlt();
        self->state = SVC_RUNNING;
        (void)recovery_validate_snapshot("/recovery/latest/latest.snap");
        self->events_handled++;
    }
}

static void svc_netd_entry(void *arg)
{
    service_t *self = (service_t *)arg;
    self->state = SVC_STOPPED;
    for (;;)
    {
        process_yield();
        cpu_hlt();
    }
}

void services_start_all(void)
{
    services_init();

    (void)services_register("initd", "initd", "System Init Manager", 1U, svc_initd_entry, NULL,
                            true, true);
    (void)services_register("logd", "logd", "System Logging Service", 2U, svc_logd_entry, "initd",
                            true, true);
    (void)services_register("devmgr", "devmgr", "Device Manager", 2U, svc_devmgr_entry, "initd",
                            true, true);
    (void)services_register("iod", "iod", "I/O Manager", 2U, svc_iod_entry, "devmgr", true, true);
    (void)services_register("storaged", "storaged", "Storage Manager", 3U, svc_storaged_entry,
                            "iod", true, true);
    (void)services_register("memd", "memd", "Memory Monitor", 3U, svc_memd_entry, "initd", true,
                            true);
    (void)services_register("consoled", "consoled", "Console Manager", 2U, svc_consoled_entry,
                            "iod", true, true);
    (void)services_register("authd", "authd", "Authentication Service", 1U, svc_authd_entry,
                            "storaged", true, true);
    (void)services_register("cudod", "cudod", "CUDO Security Service", 1U, svc_cudod_entry, "logd",
                            true, true);
    (void)services_register("blackholed", "blackhole", "Blackhole Discard Service", 3U,
                            svc_blackholed_entry, "storaged", true, true);
    (void)services_register("recoveryd", "recoveryd", "Recovery Manager", 4U, svc_recoveryd_entry,
                            "storaged", true, true);
    (void)services_register("netd", "netd", "Network Manager (lwIP)", 4U, svc_netd_entry, NULL,
                            false, false);

    (void)services_start("initd");
    (void)services_start("logd");
    (void)services_start("devmgr");
    (void)services_start("iod");
    (void)services_start("storaged");
    (void)services_start("memd");
    (void)services_start("consoled");
    (void)services_start("authd");
    (void)services_start("cudod");
    (void)services_start("blackholed");
    (void)services_start("recoveryd");
    /* netd is disabled until a network driver is available */

    klog_ok("svc", "Background system services started");
}
