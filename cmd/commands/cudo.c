#include "cmd/shell.h"
#include "console/console.h"
#include "kernel/cudo_auth.h"
#include "kernel/session.h"
#include "lib/string.h"

bool cmd_cudo(int argc, char *argv[])
{
    if (!session_active())
    {
        console_write("[CUDO] No authenticated session.\n");
        return false;
    }
    if (!session_is_root())
    {
        console_write("[CUDO] Guest sessions cannot authorize administrative operations.\n");
        return false;
    }
    if (cudo_session_authorized())
    {
        console_write("[CUDO] Administrative authorization already active.\n");
        if (argc > 1)
        {
            char line[SHELL_MAX_INPUT];
            size_t pos = 0U;
            for (int i = 1; i < argc; i++)
            {
                size_t n = strlen(argv[i]);
                if (pos + n + 2U >= sizeof(line))
                    return false;
                if (i > 1)
                    line[pos++] = ' ';
                memcpy(line + pos, argv[i], n);
                pos += n;
            }
            line[pos] = '\0';
            return shell_execute_line(line);
        }
        return true;
    }
    if (!cudo_require_authorization())
        return false;
    if (argc > 1)
    {
        char line[SHELL_MAX_INPUT];
        size_t pos = 0U;
        for (int i = 1; i < argc; i++)
        {
            size_t n = strlen(argv[i]);
            if (pos + n + 2U >= sizeof(line))
                return false;
            if (i > 1)
                line[pos++] = ' ';
            memcpy(line + pos, argv[i], n);
            pos += n;
        }
        line[pos] = '\0';
        return shell_execute_line(line);
    }
    return true;
}
