#include "kernel/auth.h"

#include "auth_hash.h"
#include "auth_storage.h"
#include "auth_validate.h"
#include "kernel/log.h"
#include "kernel/user.h"
#include "lib/string.h"

#define AUTH_ITERATIONS 4096U

static bool authentication_initialized;
static bool root_account_corrupt;

bool auth_init(void)
{
    if (!auth_hash_selftest())
    {
        klog_error("auth", "SHA-256 self-test failed");
        return false;
    }

    authentication_initialized = auth_storage_init();

    if (!authentication_initialized)
    {
        return false;
    }

    bool root_exists = false;
    bool root_corrupt = false;

    auth_storage_root_status(&root_exists, &root_corrupt);
    root_account_corrupt = root_corrupt;

    return true;
}

bool auth_root_exists(void)
{
    bool root_exists = false;
    bool root_corrupt = false;

    if (!authentication_initialized && !auth_init())
    {
        klog_error("auth", "authentication initialization failed");
        return false;
    }

    auth_storage_root_status(&root_exists, &root_corrupt);

    klog_info("auth", "root exists=%u corrupt=%u", root_exists ? 1U : 0U, root_corrupt ? 1U : 0U);

    return root_exists && !root_corrupt;
}

bool auth_root_corrupt(void)
{
    return root_account_corrupt;
}

bool auth_first_boot_setup(void)
{
    bool root_exists = false;
    bool root_corrupt = false;

    auth_storage_root_status(&root_exists, &root_corrupt);

    return !root_exists && !root_corrupt;
}

bool auth_create_root(const char *username, const char *password)
{
    klog_info("auth", "create root begin");

    if (!authentication_initialized && !auth_init())
    {
        return false;
    }

    if (!auth_validate_username(username) || !auth_validate_password(password))
    {
        return false;
    }

    bool root_exists = false;
    bool root_corrupt = false;

    auth_storage_root_status(&root_exists, &root_corrupt);

    if (root_exists || root_corrupt)
    {
        return false;
    }

    auth_account_t account;
    memset(&account, 0, sizeof(account));

    account.type = AUTH_TYPE_ROOT;
    account.uid = 1U;
    account.iterations = AUTH_ITERATIONS;
    account.passwordless = password == NULL || password[0] == '\0';

    strncpy(account.username, username, AUTH_USERNAME_MAX - 1U);
    account.username[AUTH_USERNAME_MAX - 1U] = '\0';

    if (account.passwordless)
    {
        memset(account.salt, 0, AUTH_SALT_SIZE);
        memset(account.hash, 0, AUTH_HASH_SIZE);
    }
    else
    {
        if (!auth_hash_generate_salt(account.salt))
        {
            return false;
        }

        if (!auth_hash_password(password, account.salt, account.iterations, account.hash))
        {
            return false;
        }
    }

    if (!auth_storage_write_root(&account))
    {
        klog_error("auth", "root storage write failed");
        return false;
    }

    auth_account_t verified_account;

    if (!auth_storage_read_root(&verified_account))
    {
        klog_error("auth", "root readback failed");
        return false;
    }

    if (strcmp(verified_account.username, account.username) != 0)
    {
        klog_error("auth", "root readback username mismatch");
        return false;
    }

    klog_ok("auth", "root account persisted at UID=001");
    root_account_corrupt = false;

    return true;
}

bool auth_authenticate_username(const char *username, const char *password, auth_account_t *out)
{
    if (!auth_validate_username(username) || password == NULL || out == NULL)
    {
        return false;
    }

    auth_account_t root_account;

    if (auth_storage_read_root(&root_account) && strcmp(root_account.username, username) == 0)
    {
        return auth_authenticate_uid(root_account.uid, password, out);
    }

    auth_account_t guests[AUTH_MAX_GUESTS];
    uint32_t guest_count = 0U;

    if (auth_list_guests(guests, AUTH_MAX_GUESTS, &guest_count))
    {
        for (uint32_t index = 0U; index < guest_count; index++)
        {
            if (strcmp(guests[index].username, username) == 0)
            {
                return auth_authenticate_uid(guests[index].uid, password, out);
            }
        }
    }

    return false;
}

bool auth_authenticate_uid(uint32_t uid, const char *password, auth_account_t *out)
{
    if (!authentication_initialized && !auth_init())
    {
        return false;
    }

    if (!uid_validate(uid) || password == NULL || out == NULL)
    {
        return false;
    }

    auth_account_t account;
    bool account_loaded;

    if (uid >= 1U && uid <= 99U)
    {
        account_loaded = auth_storage_read_root(&account);
    }
    else
    {
        account_loaded = auth_storage_read_guest(uid, &account);
    }

    if (!account_loaded || account.disabled)
    {
        return false;
    }

    if (account.passwordless)
    {
        if (password[0] != '\0')
        {
            return false;
        }
    }
    else
    {
        if (!auth_hash_verify(password, account.salt, account.iterations, account.hash))
        {
            return false;
        }
    }

    *out = account;
    return true;
}

bool auth_create_guest(const char *username, const char *password, auth_account_t *out)
{
    if (!authentication_initialized && !auth_init())
    {
        return false;
    }

    if (!auth_validate_username(username) || !auth_validate_password(password) || out == NULL)
    {
        return false;
    }

    uint32_t guest_uid = 0U;

    if (!uid_allocate_guest(&guest_uid))
    {
        return false;
    }

    auth_account_t guest;
    memset(&guest, 0, sizeof(guest));

    guest.type = AUTH_TYPE_GUEST;
    guest.uid = guest_uid;
    guest.iterations = AUTH_ITERATIONS;
    guest.passwordless = password == NULL || password[0] == '\0';

    strncpy(guest.username, username, AUTH_USERNAME_MAX - 1U);
    guest.username[AUTH_USERNAME_MAX - 1U] = '\0';

    if (guest.passwordless)
    {
        memset(guest.salt, 0, AUTH_SALT_SIZE);
        memset(guest.hash, 0, AUTH_HASH_SIZE);
    }
    else
    {
        if (!auth_hash_generate_salt(guest.salt))
        {
            return false;
        }

        if (!auth_hash_password(password, guest.salt, guest.iterations, guest.hash))
        {
            return false;
        }
    }

    if (!auth_storage_write_guest(&guest))
    {
        return false;
    }

    if (!auth_storage_read_guest(guest_uid, &guest))
    {
        return false;
    }

    *out = guest;
    return true;
}

bool auth_remove_guest(uint32_t uid)
{
    if (uid < 100U || uid > 199U)
    {
        return false;
    }

    auth_account_t guest;

    if (!auth_storage_read_guest(uid, &guest) || guest.type != AUTH_TYPE_GUEST)
    {
        return false;
    }

    if (!auth_storage_remove_guest(uid))
    {
        return false;
    }

    return uid_mark_deleted(uid);
}

bool auth_get_account(uint32_t uid, auth_account_t *out)
{
    if (!uid_validate(uid) || out == NULL)
    {
        return false;
    }

    if (uid <= 99U)
    {
        return auth_storage_read_root(out) && out->uid == uid;
    }

    return auth_storage_read_guest(uid, out) && out->uid == uid;
}

bool auth_list_accounts(void)
{
    return auth_storage_init();
}

bool auth_list_guests(auth_account_t *out, uint32_t max_count, uint32_t *count)
{
    return auth_storage_list_guests(out, max_count, count);
}
