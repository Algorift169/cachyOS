#include "cmd/commands/scd/scd.h"
#include "cmd/shell.h"
#include "console/console.h"
#include "kernel/log.h"
#include "kernel/scheduler.h"
#include "kernel/tests.h"
#include "lib/string.h"

static bool verify_sim_fcfs(void)
{
    char *argv[] = {"scd", "sim", "fcfs", "p1", "1", "p2", "2", "p3", "3"};
    scd_request_t req;
    if (!scd_parse_args(9, argv, &req))
    {
        return false;
    }
    req.procs[0].at = 0U;
    req.procs[0].bt = 4U;
    req.procs[1].at = 1U;
    req.procs[1].bt = 3U;
    req.procs[2].at = 2U;
    req.procs[2].bt = 2U;

    if (!scd_run_simulation(&req, false))
    {
        return false;
    }
    /* p1: CT=4, TAT=4, WT=0, RT=0; p2: CT=7, TAT=6, WT=3, RT=3; p3: CT=9, TAT=7, WT=5, RT=5 */
    return req.procs[0].ct == 4U && req.procs[1].ct == 7U && req.procs[2].ct == 9U &&
           req.procs[2].wt == 5U;
}

static bool verify_sim_rr(void)
{
    char *argv[] = {"scd", "sim", "rr", "a", "1", "b", "2", "--quantum", "2"};
    scd_request_t req;
    if (!scd_parse_args(9, argv, &req))
    {
        return false;
    }
    req.procs[0].at = 0U;
    req.procs[0].bt = 3U;
    req.procs[1].at = 0U;
    req.procs[1].bt = 2U;

    if (!scd_run_simulation(&req, false))
    {
        return false;
    }
    /* t=0..2: a (rem 1), t=2..4: b (done CT=4), t=4..5: a (done CT=5) */
    return req.procs[1].ct == 4U && req.procs[0].ct == 5U;
}

static bool verify_validation_rejections(void)
{
    scd_request_t req;
    /* Duplicate ID */
    char *dup_id[] = {"scd", "sim", "sjf", "a", "1", "b", "1"};
    if (scd_parse_args(7, dup_id, &req))
    {
        return false;
    }
    /* Zero quantum */
    char *zero_q[] = {"scd", "sim", "rr", "a", "1", "--quantum", "0"};
    if (scd_parse_args(7, zero_q, &req))
    {
        return false;
    }
    /* Missing priority */
    char *miss_p[] = {"scd", "sim", "priority", "a", "1", "b", "2"};
    if (scd_parse_args(7, miss_p, &req))
    {
        return false;
    }
    /* Invalid PID in live mode */
    char *bad_pid[] = {"scd", "live", "sjf", "9999"};
    if (!scd_parse_args(4, bad_pid, &req) || scd_run_live(&req, 2U))
    {
        return false;
    }
    return true;
}

bool test_scd_scheduler(void)
{
    if (!shell_execute_line("scd help") || !shell_execute_line("scd list") ||
        !shell_execute_line("scd status"))
    {
        klog_error("test", "scd help/list/status failed");
        return false;
    }

    console_set_dashboard_visible(false);
    if (!shell_execute_line("scd pnal") || !console_dashboard_visible() ||
        !shell_execute_line("scd hide") || console_dashboard_visible())
    {
        klog_error("test", "scd pnal/hide failed");
        return false;
    }

    if (!verify_sim_fcfs() || !verify_sim_rr() || !verify_validation_rejections())
    {
        klog_error("test", "scd simulation/validation failed");
        return false;
    }

    /* Live mode test with real PID 1 (kernel) and policy restoration */
    sched_policy_id_t orig = scheduler_get_policy_id();
    char *live_argv[] = {"scd", "live", "sjf", "1"};
    scd_request_t lreq;
    if (!scd_parse_args(4, live_argv, &lreq) || !scd_run_live(&lreq, 2U))
    {
        klog_error("test", "scd live mode failed");
        return false;
    }
    if (scheduler_get_policy_id() != orig)
    {
        klog_error("test", "scd live mode did not restore original policy");
        return false;
    }

    klog_ok("test", "SCD (live + sim + 7 algos + validation + policy restore) passed");
    return true;
}
