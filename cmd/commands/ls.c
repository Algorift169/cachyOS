#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"

bool cmd_ls(int argc, char *argv[])
{
    bool opt_long = false, opt_dirs = false, opt_files = false;
    const char *target = NULL;
    for (int i = 1; i < argc; i++)
    {
        if (shell_is_opt(argv[i]))
        {
            if (shell_opt_has(argv[i], "help"))
            {
                console_write("ls - list directory contents\nUsage: ls [options] [dir]\nOptions:\n "
                              " --long   Show type and size\n  --dirs   Show directories only\n  "
                              "--files  Show files only\n  --help   Show this help\n");
                return true;
            }
            if (shell_opt_has(argv[i], "long"))
                opt_long = true;
            if (shell_opt_has(argv[i], "dirs"))
                opt_dirs = true;
            if (shell_opt_has(argv[i], "files"))
                opt_files = true;
        }
        else if (!target)
        {
            target = argv[i];
        }
    }
    if (!target)
        target = ".";

    char path[SHELL_MAX_PATH];
    if (!shell_resolve_path(target, path, sizeof(path)))
    {
        console_printf("ls: invalid path\n");
        return false;
    }

    vfs_stat_t st;
    if (!vfs_stat(path, &st))
    {
        console_printf("ls: cannot access '%s'\n", target);
        return false;
    }
    if (st.type != VFS_TYPE_DIR)
    {
        console_printf("ls: '%s' is not a directory\n", target);
        return false;
    }

    vfs_dirent_t ent;
    uint32_t idx = 0U;
    uint32_t count = 0U;
    while (vfs_readdir(path, idx++, &ent))
    {
        if (opt_dirs && ent.type != VFS_TYPE_DIR)
            continue;
        if (opt_files && ent.type == VFS_TYPE_DIR)
            continue;
        if (ent.type == VFS_TYPE_DIR)
        {
            console_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
            if (opt_long)
                console_printf("<DIR>           %s/\n", ent.name);
            else
                console_printf("%s/\n", ent.name);
        }
        else
        {
            console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
            if (opt_long)
                console_printf("<FILE> %s\n", ent.name);
            else
                console_printf("%s\n", ent.name);
        }
        count++;
    }
    console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    if (count == 0U)
    {
        console_printf("(empty)\n");
    }
    return true;
}
