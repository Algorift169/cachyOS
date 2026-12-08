#ifndef KERNEL_SESSION_H
#define KERNEL_SESSION_H

#include "kernel/auth.h"
#include <stdbool.h>
#include <stdint.h>

bool session_create(const auth_account_t *account);
void session_logout(void);
bool session_active(void);
uint32_t session_uid(void);
auth_type_t session_type(void);
const char *session_username(void);
bool session_is_root(void);

#endif /* KERNEL_SESSION_H */
