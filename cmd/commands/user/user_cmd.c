#include "user_cmd.h"
#include "arch/x86/io.h"
#include "cmd/shell.h"
#include "console/console.h"
#include "drivers/keyboard.h"
#include "kernel/auth.h"
#include "kernel/cudo_auth.h"
#include "kernel/session.h"
#include "kernel/user.h"
#include "lib/string.h"

static bool read_password(char *out, size_t cap)
{
    size_t len = 0;
    memset(out, 0, cap);
    for (;;)
    {
        keyboard_event_t e;
        if (!keyboard_get_event(&e))
        {
            cpu_hlt();
            continue;
        }
        if (!e.pressed)
            continue;
        if (e.key == KEY_CHAR)
        {
            char c = e.character;
            if (c == '\n' || c == '\r')
                return true;
            if (c == '\b')
            {
                if (len > 0)
                {
                    len--;
                    out[len] = '\0';
                    console_write("\b");
                }
            }
            else if (c >= ' ' && c <= '~' && len + 1 < cap)
            {
                out[len++] = c;
                console_write("*");
            }
        }
    }
}

static bool require_root_cudo(void)
{
    if (!session_active() || !session_is_root())
    {
        console_write("[ERROR] Root account required.\n");
        return false;
    }
    return cudo_require_authorization();
}

bool cmd_user(int argc, char *argv[])
{
    if (argc < 2)
    {
        console_write("Usage: user add|list|remove\n");
        return false;
    }
    if (strcmp(argv[1], "add") == 0)
    {
        if (!require_root_cudo())
            return false;
        if (argc < 3)
        {
            console_write("Usage: user add <username>\n");
            return false;
        }
        char password[129], confirm[129];
        console_write("Password (optional): ");
        if (!read_password(password, sizeof(password)))
            return false;
        console_write("\n");
        if (password[0])
        {
            console_write("Confirm password: ");
            if (!read_password(confirm, sizeof(confirm)))
            {
                memset(password, 0, sizeof(password));
                return false;
            }
            console_write("\n");
            if (strcmp(password, confirm) != 0)
            {
                console_write("[ERROR] Passwords do not match.\n");
                memset(password, 0, sizeof(password));
                memset(confirm, 0, sizeof(confirm));
                return false;
            }
        }
        else
            confirm[0] = '\0';
        auth_account_t account;
        if (!auth_create_guest(argv[2], password, &account))
        {
            console_printf("[ERROR] Cannot create guest account '%s'.\n", argv[2]);
            memset(password, 0, sizeof(password));
            memset(confirm, 0, sizeof(confirm));
            return false;
        }
        console_printf("Guest created: %s UID=%03u\n", account.username, account.uid);
        memset(password, 0, sizeof(password));
        memset(confirm, 0, sizeof(confirm));
        return true;
    }
    if (strcmp(argv[1], "remove") == 0)
    {
        if (!require_root_cudo())
            return false;
        if (argc < 3 || strlen(argv[2]) != 3)
        {
            console_write("Usage: user remove <uid>\n");
            return false;
        }
        uint32_t uid = 0;
        for (int i = 0; i < 3; i++)
        {
            if (argv[2][i] < '0' || argv[2][i] > '9')
            {
                console_write("[ERROR] Invalid UID.\n");
                return false;
            }
            uid = uid * 10 + (uint32_t)(argv[2][i] - '0');
        }
        if (uid < 100 || uid > 199 || session_uid() == uid)
        {
            console_write("[ERROR] Only inactive guest accounts can be removed.\n");
            return false;
        }
        if (!auth_remove_guest(uid))
        {
            console_printf("[ERROR] Guest UID %03u not found.\n", uid);
            return false;
        }
        console_printf("Guest UID %03u removed.\n", uid);
        return true;
    }
    if (strcmp(argv[1], "list") == 0)
    {
        auth_account_t root;
        if (!auth_get_account(1, &root))
        {
            console_write("[ERROR] Root account unavailable.\n");
            return false;
        }
        console_write("UID   USERNAME       TYPE\n--------------------------\n");
        console_printf("%03u   %-14s ROOT\n", root.uid, root.username);
        auth_account_t guests[AUTH_MAX_GUESTS];
        uint32_t count = 0;
        if (auth_list_guests(guests, AUTH_MAX_GUESTS, &count))
        {
            for (uint32_t i = 0; i < count; i++)
                console_printf("%03u   %-14s GUEST\n", guests[i].uid, guests[i].username);
        }
        return true;
    }
    console_write("Usage: user add|list|remove\n");
    return false;
}
