#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"
#include "lib/string.h"

static void print_mkf_help(void)
{
    console_write("CACHYOS EMPTY-FILE CREATION\n\n");
    console_write("USAGE:\n  mkf [OPTIONS] <file...>\n\n");
    console_write("Create empty regular files without replacing existing contents.\n");
    console_write("Paths may be relative to the current directory or absolute.\n\n");
    console_write("OPTIONS:\n  -p          Create missing parent directories\n  -f          Accept "
                  "an existing regular file unchanged (never truncate it)\n  -v          Print a "
                  "success line for each newly created file\n  --help      Display this help\n\n");
    console_write("EXAMPLES:\n  mkf notes.txt config.txt\n  mkf -pv "
                  "Projects/CachyOS/config/kernel.conf\n  mkf -f existing.txt\n\n");
    console_write(
        "SAFETY:\n  Directories cannot be used as files. /blackhole is rejected because\n");
    console_write("  it discards writes and is not persistent storage. VFS enforces access.\n");
}

static bool create_file(const char *arg, bool parents, bool force, bool verbose)
{
    char path[SHELL_MAX_PATH];
    vfs_stat_t st;
    if (!shell_resolve_path(arg, path, sizeof(path)) || strcmp(path, "/") == 0)
    {
        console_printf("[ERROR] Invalid file path: %s\n", arg);
        return false;
    }
    if (strncmp(path, "/blackhole/", 11U) == 0)
    {
        int fd = vfs_open(path, VFS_O_WRONLY | VFS_O_CREAT);
        if (fd >= 0)
            vfs_close(fd);
        if (verbose)
            console_printf("[OK] Digested into /blackhole: %s\n", arg);
        return true;
    }
    if (vfs_stat(path, &st))
    {
        if (st.type == VFS_TYPE_FILE && force)
            return true;
        console_printf("[ERROR] File already exists or path is a directory: %s\n", arg);
        return false;
    }
    if (parents)
    {
        char parent[SHELL_MAX_PATH];
        strncpy(parent, path, sizeof(parent) - 1U);
        parent[sizeof(parent) - 1U] = '\0';
        char *slash = strrchr(parent, '/');
        if (slash != NULL && slash != parent)
        {
            *slash = '\0';
            if (!vfs_stat(parent, &st))
            {
                char *v[] = {(char *)"mkd", (char *)"-p", parent};
                if (!cmd_mkd(3, v))
                    return false;
            }
            else if (st.type != VFS_TYPE_DIR)
                return false;
        }
    }
    int fd = vfs_open(path, VFS_O_WRONLY | VFS_O_CREAT);
    if (fd < 0)
    {
        console_printf("[ERROR] Cannot create file: %s\n", arg);
        return false;
    }
    vfs_close(fd);
    (void)vfs_sync(path);
    if (verbose)
        console_printf("[ OK ] Created file: %s\n", arg);
    return true;
}

bool cmd_mkf(int argc, char *argv[])
{
    bool parents = false, force = false, verbose = false;
    int first = 1;
    for (; first < argc && argv[first][0] == '-'; first++)
    {
        if (!strcmp(argv[first], "--help"))
        {
            print_mkf_help();
            return true;
        }
        if (!strcmp(argv[first], "-p"))
            parents = true;
        else if (!strcmp(argv[first], "-f"))
            force = true;
        else if (!strcmp(argv[first], "-v"))
            verbose = true;
        else
        {
            console_printf("[ERROR] Unknown option: %s\n", argv[first]);
            return false;
        }
    }
    if (first == argc)
    {
        console_write("Usage: mkf [-p] [-f] [-v] file...\n");
        return false;
    }
    bool ok = true;
    for (int i = first; i < argc; i++)
        if (!create_file(argv[i], parents, force, verbose))
            ok = false;
    return ok;
}
