#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"
#include "lib/format.h"
#include "lib/string.h"

#define TREE_MAX_DEPTH   6U
#define TREE_MAX_ENTRIES 64U

static void tree_walk(const char *path, uint32_t depth, uint32_t *printed) {
    if (depth >= TREE_MAX_DEPTH || *printed >= TREE_MAX_ENTRIES) {
        return;
    }

    vfs_dirent_t ent;
    uint32_t idx = 0U;
    while (*printed < TREE_MAX_ENTRIES && vfs_readdir(path, idx++, &ent)) {
        for (uint32_t d = 0; d < depth; d++) {
            console_write("|   ");
        }
        if (ent.type == VFS_TYPE_DIR) {
            console_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
            console_printf("|-- %s/\n", ent.name);
            console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
            (*printed)++;

            char child[SHELL_MAX_PATH];
            if (strcmp(path, "/") == 0) {
                snprintf(child, sizeof(child), "/%s", ent.name);
            } else {
                snprintf(child, sizeof(child), "%s/%s", path, ent.name);
            }
            tree_walk(child, depth + 1U, printed);
        } else {
            console_printf("|-- %s\n", ent.name);
            (*printed)++;
        }
    }
}

bool cmd_tree(int argc, char *argv[]) {
    char path[SHELL_MAX_PATH];
    const char *target = (argc > 1) ? argv[1] : ".";
    if (!shell_resolve_path(target, path, sizeof(path))) {
        console_printf("tree: invalid path\n");
        return false;
    }

    vfs_stat_t st;
    if (!vfs_stat(path, &st) || st.type != VFS_TYPE_DIR) {
        console_printf("tree: '%s': not a directory\n", target);
        return false;
    }

    console_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    console_printf("%s/\n", path);
    console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

    uint32_t printed = 0U;
    tree_walk(path, 0U, &printed);
    if (printed >= TREE_MAX_ENTRIES) {
        console_printf("... (output truncated)\n");
    }
    return true;
}
