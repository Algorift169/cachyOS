#ifndef AUTH_STORAGE_H
#define AUTH_STORAGE_H
#include "kernel/auth.h"
#include <stdbool.h>
#include <stdint.h>
bool auth_storage_init(void);
bool auth_storage_root_status(bool *exists, bool *corrupt);
bool auth_storage_read_root(auth_account_t *out);
bool auth_storage_write_root(const auth_account_t *account);
bool auth_storage_read_guest(uint32_t uid, auth_account_t *out);
bool auth_storage_write_guest(const auth_account_t *account);
bool auth_storage_remove_guest(uint32_t uid);
bool auth_storage_list_guests(auth_account_t *out, uint32_t max_count, uint32_t *count);
bool auth_storage_read_uid_state(uint32_t *next_guest, uint32_t deleted_bitmap[4]);
bool auth_storage_write_uid_state(uint32_t next_guest, const uint32_t deleted_bitmap[4]);
#endif
