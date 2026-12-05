#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"

bool cmd_print(int argc, char *argv[]) {
    if (argc == 2 && !shell_arg_was_quoted(1)) {
        char path[SHELL_MAX_PATH];
        vfs_stat_t st;
        if (!shell_resolve_path(argv[1], path, sizeof(path)) ||
            !vfs_stat(path, &st) || st.type != VFS_TYPE_FILE) {
            console_write("print: file not found: ");
            console_write(argv[1]);
            console_write("\n");
            return false;
        }
        int fd = vfs_open(path, VFS_O_RDONLY);
        if (fd < 0) {
            console_write("print: cannot open file\n");
            return false;
        }
        char buf[256];
        int32_t nr;
        while ((nr = vfs_read(fd, buf, sizeof(buf) - 1U)) > 0) {
            buf[nr] = '\0';
            console_write(buf);
        }
        vfs_close(fd);
        console_write("\n");
        return true;
    }

    for (int i = 1; i < argc; i++) {
        if (i > 1) {
            console_write(" ");
        }
        console_write(argv[i]);
    }
    console_write("\n");
    return true;
}
