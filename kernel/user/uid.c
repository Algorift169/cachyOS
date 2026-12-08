#include "kernel/user.h"

#include "../auth/auth_storage.h"
#include "kernel/auth.h"

#include <stddef.h>

static uint32_t deleted_guest_uids[4];
static uint32_t next_guest_uid = 100U;

bool uid_validate(uint32_t uid)
{
    return uid >= 1U && uid <= 199U;
}

bool uid_is_root(uint32_t uid)
{
    return uid >= 1U && uid <= 99U;
}

bool uid_allocate_root(uint32_t *uid)
{
    if (uid == NULL)
    {
        return false;
    }

    auth_account_t existing_account;

    if (auth_storage_read_root(&existing_account))
    {
        return false;
    }

    *uid = 1U;
    return true;
}

bool uid_allocate_guest(uint32_t *uid)
{
    if (uid == NULL)
    {
        return false;
    }

    (void)auth_storage_read_uid_state(&next_guest_uid, deleted_guest_uids);

    for (uint32_t candidate = 100U; candidate <= 199U; candidate++)
    {
        uint32_t word_index = (candidate - 100U) / 32U;
        uint32_t bit_index = (candidate - 100U) % 32U;

        if ((deleted_guest_uids[word_index] & (1U << bit_index)) != 0U)
        {
            continue;
        }

        auth_account_t existing_account;

        if (auth_storage_read_guest(candidate, &existing_account))
        {
            continue;
        }

        if (candidate < next_guest_uid)
        {
            continue;
        }

        *uid = candidate;

        if (candidate == 199U)
        {
            next_guest_uid = 199U;
        }
        else
        {
            next_guest_uid = candidate + 1U;
        }

        return auth_storage_write_uid_state(next_guest_uid, deleted_guest_uids);
    }

    return false;
}

bool uid_mark_deleted(uint32_t uid)
{
    if (uid < 100U || uid > 199U)
    {
        return false;
    }

    (void)auth_storage_read_uid_state(&next_guest_uid, deleted_guest_uids);

    uint32_t word_index = (uid - 100U) / 32U;
    uint32_t bit_index = (uid - 100U) % 32U;

    deleted_guest_uids[word_index] |= (1U << bit_index);

    return auth_storage_write_uid_state(next_guest_uid, deleted_guest_uids);
}
