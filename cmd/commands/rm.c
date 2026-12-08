#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"
#include "lib/format.h"
#include "lib/string.h"

#define RM_DEPTH_LIMIT 16U
static void print_rm_help(void)
{
    console_write("CACHYOS FILE AND DIRECTORY REMOVAL\n\n");
    console_write("USAGE:\n  rm [OPTIONS] <path...>\n\n");
    console_write("Remove regular files or empty directories. Recursive removal visits\n");
    console_write("children first. Targets are pre-checked before a multi-target operation.\n\n");
    console_write("OPTIONS:\n  -r, --recursive  Remove directory contents recursively\n");
    console_write("  -f, --force      Ignore paths that do not exist\n");
    console_write("  -v, --verbose    Print each entry as it is removed\n");
    console_write("  -i, --interactive Not available in the current keyboard shell\n");
    console_write("  --help           Display this help\n\n");
    console_write("EXAMPLES:\n  rm notes.txt old.txt\n  rm -v empty-folder\n");
    console_write("  rm -rf Projects\n\n");
    console_write("SAFETY:\n  /, /boot, /system, /recovery, /backtrack, /cudo, /blackhole and\n");
    console_write("  /process are protected. Recursive traversal is limited to 16 levels.\n");
    console_write("  Removal requires VFS parent-directory write access; -f does not bypass it.\n");
    console_write("  A failure during recursion may leave earlier children already removed.\n");
}
static bool protected_path(const char *p)
{
    static const char *const roots[] = {"/",          "/boot", "/system",    "/recovery",
                                        "/backtrack", "/cudo", "/blackhole", "/process"};
    for (uint32_t i = 0; i < sizeof(roots) / sizeof(roots[0]); i++)
        if (!strcmp(p, roots[i]))
            return true;
    return false;
}
/* Removing cwd (or one of its ancestors) strands relative-path commands. */
static bool contains_shell_cwd(const char *target)
{
    const char *cwd = shell_get_cwd();
    if (target == NULL || cwd == NULL)
        return false;
    size_t n = strlen(target);
    return strcmp(target, cwd) == 0 ||
           (strncmp(cwd, target, n) == 0 && (n == 1U || target[n - 1U] == '/' || cwd[n] == '/'));
}
static bool remove_path(const char *path, bool recursive, bool verbose, uint32_t depth)
{
    vfs_stat_t st;
    if (!vfs_stat(path, &st))
        return false;
    if (protected_path(path) || contains_shell_cwd(path))
    {
        console_printf("[ERROR] Protected path (system or current directory): %s\n", path);
        return false;
    }
    if (st.type == VFS_TYPE_DIR)
    {
        vfs_dirent_t ent;
        if (!vfs_readdir(path, 0, &ent))
        { /* Empty or unsupported enumeration. */
        }
        else if (!recursive)
        {
            console_printf("[ERROR] Cannot remove non-empty directory without -r: %s\n", path);
            return false;
        }
        else
        {
            if (depth >= RM_DEPTH_LIMIT)
                return false;
            uint32_t i = 0;
            while (vfs_readdir(path, i++, &ent))
            {
                char child[SHELL_MAX_PATH];
                int n = snprintf(child, sizeof(child), "%s%s%s", path,
                                 (!strcmp(path, "/")) ? "" : "/", ent.name);
                if (n < 0 || (size_t)n >= sizeof(child) || protected_path(child) ||
                    contains_shell_cwd(child) || !remove_path(child, true, verbose, depth + 1U))
                    return false;
            }
        }
    }
    if (verbose)
        console_printf("Removing: %s%s\n", path, st.type == VFS_TYPE_DIR ? "/" : "");
    return vfs_unlink(path);
}
bool cmd_rm(int argc, char *argv[])
{
    bool recursive = false, force = false, verbose = false;
    int first = 1;
    for (; first < argc && argv[first][0] == '-'; first++)
    {
        const char *o = argv[first];
        if (!strcmp(o, "--help"))
        {
            print_rm_help();
            return true;
        }
        if (!strcmp(o, "-r") || !strcmp(o, "--recursive"))
            recursive = true;
        else if (!strcmp(o, "-f") || !strcmp(o, "--force"))
            force = true;
        else if (!strcmp(o, "-v") || !strcmp(o, "--verbose"))
            verbose = true;
        else if (!strcmp(o, "-i") || !strcmp(o, "--interactive"))
        {
            console_write("[ERROR] Interactive input is unavailable in this shell.\n");
            return false;
        }
        else
        {
            console_printf("[ERROR] Unknown option: %s\n", o);
            return false;
        }
    }
    if (first == argc)
    {
        console_write("Usage: rm [-rfv] path...\n");
        return false;
    }
    /* Keep stack use bounded: shell dispatch already owns input/argv buffers. */
    char target[SHELL_MAX_PATH];
    vfs_stat_t st;
    for (int i = first; i < argc; i++)
    {
        if (!shell_resolve_path(argv[i], target, sizeof(target)) || protected_path(target) ||
            contains_shell_cwd(target))
        {
            console_printf("[ERROR] Protected or invalid target (includes current directory): %s\n",
                           argv[i]);
            return false;
        }
        if (!vfs_stat(target, &st))
        {
            if (force)
                continue;
            console_printf("[ERROR] File not found: %s\n", argv[i]);
            return false;
        }
        if (st.type == VFS_TYPE_DIR && !recursive && vfs_readdir(target, 0, &(vfs_dirent_t){0}))
        {
            console_printf("[ERROR] Cannot remove non-empty directory without -r.\n");
            return false;
        }
    }
    bool ok = true;
    for (int i = first; i < argc; i++)
    {
        if (!shell_resolve_path(argv[i], target, sizeof(target)))
        {
            ok = false;
            continue;
        }
        if (vfs_stat(target, &st) && !remove_path(target, recursive, verbose, 0U))
        {
            console_printf("[ERROR] Failed to remove: %s\n", argv[i]);
            ok = false;
        }
    }
    return ok;
}
