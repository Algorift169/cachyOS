#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"
#include "lib/string.h"

/* Declared in cmd/shell.c */
extern char shell_cwd[SHELL_MAX_PATH];

bool cmd_cd(int argc, char *argv[])
{
    bool go_home = false, show_pwd = false;
    const char *target = NULL;
    for (int i = 1; i < argc; i++)
    {
        if (shell_is_opt(argv[i]))
        {
            if (shell_opt_has(argv[i], "help"))
            {
                console_write("cd - change directory\nUsage: cd [options] [dir]\nOptions:\n  "
                              "--home  Go to home directory\n  --pwd   Print directory after "
                              "changing\n  --help  Show this help\n");
                return true;
            }
            if (shell_opt_has(argv[i], "home"))
                go_home = true;
            if (shell_opt_has(argv[i], "pwd"))
                show_pwd = true;
        }
        else if (!target)
        {
            target = argv[i];
        }
    }

    char path[SHELL_MAX_PATH];
    if (go_home || !target)
    {
        target = SHELL_HOME_DIR;
    }
    else if (strcmp(target, "v..") == 0)
    {
        target = "..";
    }

    if (strcmp(target, ".") == 0)
    {
        strncpy(path, shell_cwd, sizeof(path) - 1U);
        path[sizeof(path) - 1U] = '\0';
    }
    else if (strcmp(target, "..") == 0)
    {
        if (strcmp(shell_cwd, "/") == 0)
        {
            strncpy(path, "/", sizeof(path) - 1U);
            path[sizeof(path) - 1U] = '\0';
        }
        else
        {
            char parent[SHELL_MAX_PATH];
            strncpy(parent, shell_cwd, sizeof(parent) - 1U);
            parent[sizeof(parent) - 1U] = '\0';
            char *slash = strrchr(parent, '/');
            if (slash == parent)
            {
                strcpy(parent, "/");
            }
            else if (slash != NULL)
            {
                *slash = '\0';
            }
            strncpy(path, parent, sizeof(path) - 1U);
            path[sizeof(path) - 1U] = '\0';
        }
    }
    else if (!shell_resolve_path(target, path, sizeof(path)))
    {
        console_printf("cd: invalid path '%s'\n", target);
        return false;
    }

    vfs_stat_t st;
    if (!vfs_stat(path, &st))
    {
        console_printf("cd: '%s': no such directory\n", target);
        return false;
    }
    if (st.type != VFS_TYPE_DIR)
    {
        console_printf("cd: '%s': not a directory\n", target);
        return false;
    }

    strncpy(shell_cwd, path, SHELL_MAX_PATH - 1U);
    shell_cwd[SHELL_MAX_PATH - 1U] = '\0';
    if (show_pwd)
        console_printf("%s\n", shell_cwd);
    return true;
}
