#include "kernel/cudo_auth.h"

#include "arch/x86/io.h"
#include "console/console.h"
#include "drivers/keyboard.h"
#include "kernel/auth.h"
#include "kernel/auth/auth_hash.h"
#include "kernel/session.h"
#include "lib/string.h"

#define CUDO_PASSWORD_MAX 128U

static bool read_cudo_password(char *password, size_t password_capacity, size_t *password_length)
{
    size_t length = 0U;

    memset(password, 0, password_capacity);

    for (;;)
    {
        keyboard_event_t event;

        if (!keyboard_get_event(&event))
        {
            cpu_hlt();
            continue;
        }

        if (!event.pressed)
        {
            continue;
        }

        if (event.key == KEY_ESCAPE)
        {
            auth_hash_clear(password, password_capacity);
            return false;
        }

        if (event.key != KEY_CHAR)
        {
            continue;
        }

        char character = event.character;

        if (character == '\n' || character == '\r')
        {
            password[length] = '\0';
            console_write("\n");
            *password_length = length;
            return true;
        }

        if (character == '\b')
        {
            if (length > 0U)
            {
                length--;
                password[length] = '\0';
                console_write("\b ");
                console_write("\b");
            }

            continue;
        }

        if (character >= ' ' && character <= '~' && length < password_capacity - 1U)
        {
            password[length] = character;
            length++;
            password[length] = '\0';
            console_write("*");
        }
    }
}

static bool verify_cudo_password(const auth_account_t *account, const char *password,
                                 size_t password_length)
{
    if (account->passwordless)
    {
        return password_length == 0U;
    }

    auth_account_t verified_account;
    return auth_authenticate_uid(session_uid(), password, &verified_account);
}

bool cudo_require_authorization(void)
{
    if (cudo_session_authorized())
    {
        return true;
    }

    if (!session_active() || !session_is_root())
    {
        return false;
    }

    return cudo_authorize_interactive();
}

bool cudo_authorize_interactive(void)
{
    if (!session_active() || !session_is_root())
    {
        return false;
    }

    if (cudo_session_authorized())
    {
        return true;
    }

    console_write("[CUDO] Root authorization required.\nPassword: ");

    char password[CUDO_PASSWORD_MAX + 1U];
    size_t password_length = 0U;

    if (!read_cudo_password(password, sizeof(password), &password_length))
    {
        return false;
    }

    auth_account_t account;

    if (!auth_get_account(session_uid(), &account))
    {
        auth_hash_clear(password, sizeof(password));
        console_write("[CUDO] Invalid authenticated account.\n");
        return false;
    }

    bool authorized = verify_cudo_password(&account, password, password_length);

    auth_hash_clear(password, sizeof(password));

    if (!authorized)
    {
        console_write("[CUDO] Authentication failed.\n");
        return false;
    }

    cudo_session_set_authorized(true);
    console_write("[CUDO] Administrative authorization active.\n");
    return true;
}
