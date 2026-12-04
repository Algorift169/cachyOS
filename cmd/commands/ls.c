#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"

bool cmd_ls(int argc, char *argv[]) {
    char path[SHELL_MAX_PATH];
    const char *target = (argc > 1) ? argv[1] : ".";
    if (!shell_resolve_path(target, path, sizeof(path))) {
        console_printf("ls: invalid path\n");
        return false;
    }

    vfs_stat_t st;
    if (!vfs_stat(path, &st)) {
        console_printf("ls: cannot access '%s'\n", target);
        return false;
    }
    if (st.type != VFS_TYPE_DIR) {
        console_printf("ls: '%s' is not a directory\n", target);
        return false;
    }

    vfs_dirent_t ent;
    uint32_t idx = 0U;
    uint32_t count = 0U;
    while (vfs_readdir(path, idx++, &ent)) {
        if (ent.type == VFS_TYPE_DIR) {
            console_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
            console_printf("%s/\n", ent.name);
        } else {
            console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
            console_printf("%s\n", ent.name);
        }
        count++;
    }
    console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    if (count == 0U) {
        console_printf("(empty)\n");
    }
    return true;
}
