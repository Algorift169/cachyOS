#include "kernel/session.h"

#include "drivers/timer.h"
#include "fs/vfs.h"
#include "lib/string.h"

static bool session_active_flag;
static auth_account_t current_account;
static uint64_t session_start_tick;
static bool cudo_authorization_active;

bool session_create(const auth_account_t *account)
{
    if (account == NULL)
    {
        return false;
    }

    memset(&current_account, 0, sizeof(current_account));
    current_account = *account;
    session_active_flag = true;
    session_start_tick = timer_get_ticks();
    cudo_authorization_active = false;

    uint32_t gid = account->type == AUTH_TYPE_ROOT ? 0U : 100U;
    vfs_set_credentials(account->uid, gid);

    return true;
}

void session_logout(void)
{
    cudo_authorization_active = false;
    memset(&current_account, 0, sizeof(current_account));
    session_active_flag = false;
    session_start_tick = 0U;

    vfs_set_credentials(0U, 0U);
}

bool session_active(void)
{
    return session_active_flag;
}

uint32_t session_uid(void)
{
    if (!session_active_flag)
    {
        return 0U;
    }

    return current_account.uid;
}

auth_type_t session_type(void)
{
    if (!session_active_flag)
    {
        return AUTH_TYPE_GUEST;
    }

    return current_account.type;
}

const char *session_username(void)
{
    if (!session_active_flag)
    {
        return "";
    }

    return current_account.username;
}

bool session_is_root(void)
{
    return session_active_flag && current_account.type == AUTH_TYPE_ROOT;
}

bool cudo_session_authorized(void)
{
    return cudo_authorization_active;
}

void cudo_session_set_authorized(bool authorized)
{
    cudo_authorization_active = session_active_flag && authorized;
}
