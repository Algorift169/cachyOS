#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"

bool cmd_print(int argc, char *argv[])
{
    bool no_nl = false;
    int first_arg = 1;
    while (first_arg < argc && !shell_arg_was_quoted(first_arg) && shell_is_opt(argv[first_arg]))
    {
        if (shell_opt_has(argv[first_arg], "help"))
        {
            console_write(
                "print - print file contents or quoted text\nUsage: print [options] <file | "
                "\"text\">\nOptions:\n  --nonl  Omit trailing newline\n  --help  Show this help\n");
            return true;
        }
        if (shell_opt_has(argv[first_arg], "nonl"))
            no_nl = true;
        first_arg++;
    }

    if (first_arg < argc && first_arg + 1 == argc && !shell_arg_was_quoted(first_arg))
    {
        char path[SHELL_MAX_PATH];
        vfs_stat_t st;
        if (!shell_resolve_path(argv[first_arg], path, sizeof(path)) || !vfs_stat(path, &st) ||
            st.type != VFS_TYPE_FILE)
        {
            console_write("print: file not found: ");
            console_write(argv[first_arg]);
            console_write("\n");
            return false;
        }
        int fd = vfs_open(path, VFS_O_RDONLY);
        if (fd < 0)
        {
            console_write("print: cannot open file\n");
            return false;
        }
        char buf[256];
        int32_t nr;
        while ((nr = vfs_read(fd, buf, sizeof(buf) - 1U)) > 0)
        {
            buf[nr] = '\0';
            console_write(buf);
        }
        vfs_close(fd);
        if (!no_nl)
            console_write("\n");
        return true;
    }

    for (int i = first_arg; i < argc; i++)
    {
        if (i > first_arg)
        {
            console_write(" ");
        }
        console_write(argv[i]);
    }
    if (!no_nl)
        console_write("\n");
    return true;
}
