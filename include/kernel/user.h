#ifndef KERNEL_USER_H
#define KERNEL_USER_H

#include "kernel/auth.h"
#include <stdbool.h>
#include <stdint.h>

bool uid_validate(uint32_t uid);
bool uid_is_root(uint32_t uid);
bool uid_allocate_root(uint32_t *uid);
bool uid_allocate_guest(uint32_t *uid);
bool uid_mark_deleted(uint32_t uid);
bool user_list(auth_account_t *out, uint32_t max_count, uint32_t *count);

#endif /* KERNEL_USER_H */
