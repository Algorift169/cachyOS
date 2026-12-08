#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"
#include "lib/format.h"
#include "lib/string.h"

static void print_mkd_help(void)
{
    console_write("CACHYOS DIRECTORY CREATION\n\n");
    console_write("USAGE:\n  mkd [OPTIONS] <directory...>\n\n");
    console_write("Create one or more directories in the persistent filesystem.\n");
    console_write("Relative paths are resolved from the current working directory;\n");
    console_write("absolute paths begin at /. Existing directories are errors unless -p.\n\n");
    console_write("OPTIONS:\n  -p          Create missing parent directories; accept existing "
                  "directories\n  -v          Print a success line for each newly created "
                  "directory\n  --help      Display this help\n\n");
    console_write("EXAMPLES:\n  mkd Projects Documents Downloads\n  mkd -pv Projects/CachyOS/src\n "
                  " mkd /users/home/Desktop/Archive\n\n");
    console_write(
        "NOTES:\n  Creation uses VFS permissions and the mounted persistent filesystem.\n");
}

static bool make_one(const char *arg, bool parents, bool verbose)
{
    char path[SHELL_MAX_PATH];
    if (!shell_resolve_path(arg, path, sizeof(path)) || strcmp(path, "/") == 0)
    {
        console_printf("[ERROR] Invalid directory path: %s\n", arg);
        return false;
    }
    if (strncmp(path, "/blackhole/", 11U) == 0)
    {
        if (verbose)
            console_printf("[OK] Digested into /blackhole: %s\n", arg);
        return true;
    }
    vfs_stat_t st;
    if (vfs_stat(path, &st))
    {
        if (parents && st.type == VFS_TYPE_DIR)
            return true;
        console_printf("[ERROR] Directory already exists or path is a file: %s\n", arg);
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
            if (!vfs_stat(parent, &st) && !make_one(parent, true, false))
                return false;
        }
    }
    if (!vfs_mkdir(path))
    {
        console_printf("[ERROR] Cannot create directory: %s\n", arg);
        return false;
    }
    if (verbose)
        console_printf("[ OK ] Created directory: %s\n", arg);
    return true;
}

bool cmd_mkd(int argc, char *argv[])
{
    bool parents = false, verbose = false;
    int first = 1;
    for (; first < argc && argv[first][0] == '-'; first++)
    {
        if (strcmp(argv[first], "--help") == 0)
        {
            print_mkd_help();
            return true;
        }
        if (strcmp(argv[first], "-p") == 0)
            parents = true;
        else if (strcmp(argv[first], "-v") == 0)
            verbose = true;
        else
        {
            console_printf("[ERROR] Unknown option: %s\n", argv[first]);
            return false;
        }
    }
    if (first == argc)
    {
        console_write("Usage: mkd [-p] [-v] directory...\n");
        return false;
    }
    bool ok = true;
    for (int i = first; i < argc; i++)
        if (!make_one(argv[i], parents, verbose))
            ok = false;
    return ok;
}
