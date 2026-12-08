#include "kernel/log.h"
#include "kernel/panic.h"
#include "mm/paging_inspect.h"

bool test_paging_check(void) {
    paging_check_report_t report;
    paging_run_checks(0U, &report);
    KASSERT(report.count > 0U);
    KASSERT(report.overall_pass);

    klog_ok("test", "paging_check_test passed (%u checks)", report.count);
    return true;
}
