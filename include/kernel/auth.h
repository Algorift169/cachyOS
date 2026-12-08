#ifndef KERNEL_AUTH_H
#define KERNEL_AUTH_H

#include <stdbool.h>
#include <stdint.h>

#define AUTH_USERNAME_MAX 32U
#define AUTH_UID_TEXT_LEN 3U
#define AUTH_SALT_SIZE 16U
#define AUTH_HASH_SIZE 32U
#define AUTH_MAX_GUESTS 100U

typedef enum
{
    AUTH_TYPE_ROOT = 1U,
    AUTH_TYPE_GUEST = 2U
} auth_type_t;

typedef struct
{
    auth_type_t type;
    uint32_t uid;
    char username[AUTH_USERNAME_MAX];
    bool passwordless;
    bool disabled;
    uint8_t salt[AUTH_SALT_SIZE];
    uint8_t hash[AUTH_HASH_SIZE];
    uint32_t iterations;
} auth_account_t;

bool auth_init(void);
bool auth_root_exists(void);
bool auth_root_corrupt(void);
bool auth_first_boot_setup(void);
bool auth_authenticate_uid(uint32_t uid, const char *password, auth_account_t *out);
bool auth_authenticate_username(const char *username, const char *password, auth_account_t *out);
bool auth_create_root(const char *username, const char *password);
bool auth_create_guest(const char *username, const char *password, auth_account_t *out);
bool auth_remove_guest(uint32_t uid);
bool auth_list_accounts(void);
bool auth_list_guests(auth_account_t *out, uint32_t max_count, uint32_t *count);
bool auth_get_account(uint32_t uid, auth_account_t *out);

#endif /* KERNEL_AUTH_H */
