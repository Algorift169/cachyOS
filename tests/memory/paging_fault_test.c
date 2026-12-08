#include "kernel/log.h"
#include "kernel/panic.h"
#include "mm/paging_inspect.h"

bool test_paging_fault(void) {
    registers_t regs = {0};
    regs.rip = 0x00100000ULL;

    regs.err_code = 0x00ULL; /* Non-present read */
    paging_fault_record(0xDEADBEEFULL, &regs);

    regs.err_code = 0x02ULL; /* Non-present write */
    paging_fault_record(0xCAFEBABEULL, &regs);

    regs.err_code = 0x03ULL; /* Write protection violation */
    paging_fault_record(0x00100000ULL, &regs);

    regs.err_code = 0x08ULL; /* Reserved bit */
    paging_fault_record(0x00200000ULL, &regs);

    regs.err_code = 0x10ULL; /* Instruction fetch */
    paging_fault_record(0x00300000ULL, &regs);

    paging_fault_stats_t fs;
    paging_fault_get_stats(&fs);
    KASSERT(fs.total_faults >= 5ULL);
    KASSERT(fs.history_count >= 5U);

    klog_ok("test", "paging_fault_test passed (total=%llu)",
            (unsigned long long)fs.total_faults);
    return true;
}
