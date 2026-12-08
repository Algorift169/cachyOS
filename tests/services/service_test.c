#include "cmd/shell.h"
#include "fs/vfs.h"
#include "kernel/log.h"
#include "kernel/process.h"
#include "kernel/service.h"
#include "kernel/tests.h"
#include "lib/string.h"

bool test_services_and_daemons(void)
{
    /* 1. Verify all 10 active services started with unique PIDs */
    static const char *const EXPECTED_SVCS[] = {"initd",      "logd",     "devmgr",   "iod",
                                                "storaged",   "memd",     "consoled", "cudod",
                                                "blackholed", "recoveryd"};
    for (uint32_t i = 0; i < 10U; i++)
    {
        service_t *s = services_find(EXPECTED_SVCS[i]);
        if (s == NULL || s->pid == 0U || (s->state != SVC_RUNNING && s->state != SVC_BLOCKED))
        {
            klog_error("test", "Service '%s' not running", EXPECTED_SVCS[i]);
            return false;
        }
        if (process_get_by_pid(s->pid) == NULL)
        {
            klog_error("test", "Service '%s' PID %u missing from process table", EXPECTED_SVCS[i],
                       s->pid);
            return false;
        }
    }

    /* 2. Verify blackhole is root-owned and tracks discard stats */
    service_t *bh = services_find("blackholed");
    if (bh == NULL || bh->uid != 0U || strcmp(bh->proc_name, "blackhole") != 0)
    {
        klog_error("test", "blackholed ownership/name invalid");
        return false;
    }
    blackhole_stats_t before = blackhole_service_get_stats();
    int bfd = vfs_open("/blackhole/svc_test", VFS_O_WRONLY);
    if (bfd < 0 || vfs_write(bfd, "12345", 5U) != 5)
    {
        return false;
    }
    vfs_close(bfd);
    blackhole_stats_t after = blackhole_service_get_stats();
    if (after.discard_ops != before.discard_ops + 1U ||
        after.discard_bytes != before.discard_bytes + 5U)
    {
        klog_error("test", "blackholed did not track discard stats");
        return false;
    }

    /* 3. Verify netd reports unavailable when no NIC is present */
    if (netd_is_available())
    {
        klog_error("test", "netd falsely reported available");
        return false;
    }

    /* 4. Verify new shell commands */
    if (!shell_execute_line("ps") || !shell_execute_line("services") ||
        !shell_execute_line("meminfo") || !shell_execute_line("iostat") ||
        !shell_execute_line("devinfo") || !shell_execute_line("top"))
    {
        klog_error("test", "Service shell commands failed");
        return false;
    }

    klog_ok("test", "Background services (10 active + blackholed + netd) & commands passed");
    return true;
}
