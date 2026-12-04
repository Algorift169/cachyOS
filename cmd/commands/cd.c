#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"
#include "lib/string.h"

/* Declared in cmd/shell.c */
extern char shell_cwd[SHELL_MAX_PATH];

bool cmd_cd(int argc, char *argv[]) {
    char path[SHELL_MAX_PATH];
    const char *target = (argc > 1) ? argv[1] : SHELL_HOME_DIR;

    if (!shell_resolve_path(target, path, sizeof(path))) {
        console_printf("cd: invalid path '%s'\n", target);
        return false;
    }

    vfs_stat_t st;
    if (!vfs_stat(path, &st)) {
        console_printf("cd: '%s': no such directory\n", target);
        return false;
    }
    if (st.type != VFS_TYPE_DIR) {
        console_printf("cd: '%s': not a directory\n", target);
        return false;
    }

    strncpy(shell_cwd, path, SHELL_MAX_PATH - 1U);
    shell_cwd[SHELL_MAX_PATH - 1U] = '\0';
    return true;
}
