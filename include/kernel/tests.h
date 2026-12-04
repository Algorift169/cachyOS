#ifndef KERNEL_TESTS_H
#define KERNEL_TESTS_H

#include <stdbool.h>

bool test_memory_subsystems(void);
bool test_filesystem_and_syscalls(void);
bool test_scheduler_and_multitasking(void);
bool test_persistence_and_security(void);
bool test_shell_console(void);
bool test_services_and_daemons(void);
bool test_scd_scheduler(void);

#endif /* KERNEL_TESTS_H */
