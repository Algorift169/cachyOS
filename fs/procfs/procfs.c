#include "fs/procfs.h"
#include "fs/vfs.h"
#include "kernel/log.h"
#include "kernel/process.h"
#include "lib/format.h"
#include "lib/string.h"
#include "mm/heap.h"

static const vfs_node_ops_t procfs_ops;

static vfs_node_t *procfs_make_node(const char *name, uint32_t ino, uint32_t type)
{
    vfs_node_t *node = (vfs_node_t *)kcalloc(1, sizeof(vfs_node_t));
    if (node == NULL)
    {
        return NULL;
    }
    strncpy(node->name, name, VFS_MAX_NAME - 1);
    node->name[VFS_MAX_NAME - 1] = '\0';
    node->inode = ino;
    node->type = type;
    node->mode = (type == VFS_TYPE_DIR) ? 0555U : 0444U;
    node->uid = 0U;
    node->gid = 0U;
    node->ops = &procfs_ops;
    return node;
}

static uint32_t parse_uint(const char *s, bool *ok)
{
    uint32_t val = 0U;
    if (s == NULL || *s == '\0')
    {
        *ok = false;
        return 0U;
    }
    for (size_t i = 0; s[i] != '\0'; i++)
    {
        if (s[i] < '0' || s[i] > '9')
        {
            *ok = false;
            return 0U;
        }
        val = val * 10U + (uint32_t)(s[i] - '0');
    }
    *ok = true;
    return val;
}

static int32_t procfs_read(vfs_node_t *node, uint32_t offset, uint32_t size, void *buf)
{
    if (node == NULL || buf == NULL || node->type != VFS_TYPE_FILE)
    {
        return -1;
    }
    char data[512];
    int len = 0;

    if (strcmp(node->name, "status") == 0)
    {
        pcb_t *procs[PROCESS_MAX_PROCS];
        uint32_t count = process_list(procs, PROCESS_MAX_PROCS);
        len = snprintf(data, sizeof(data), "active_processes=%u\n", count);
    }
    else
    {
        bool ok = false;
        uint32_t pid = parse_uint(node->name, &ok);
        pcb_t *p = ok ? process_get_by_pid(pid) : NULL;
        if (p == NULL)
        {
            return -1;
        }
        len = snprintf(data, sizeof(data),
                       "pid=%u\nppid=%u\nname=%s\nstate=%s\npriority=%u\n"
                       "executed_ticks=%u\ncontext_switches=%u\n",
                       p->pid, p->ppid, p->name, pcb_state_name(p->state), p->priority,
                       p->executed_ticks, p->context_switches);
    }

    if (len <= 0)
    {
        return 0;
    }
    uint32_t total = (uint32_t)len;
    if (offset >= total)
    {
        return 0;
    }
    uint32_t to_copy = total - offset;
    if (to_copy > size)
    {
        to_copy = size;
    }
    memcpy(buf, data + offset, to_copy);
    return (int32_t)to_copy;
}

static bool procfs_readdir(vfs_node_t *node, uint32_t index, vfs_dirent_t *out)
{
    if (node == NULL || out == NULL || node->type != VFS_TYPE_DIR)
    {
        return false;
    }
    if (index == 0U)
    {
        strncpy(out->name, "status", VFS_MAX_NAME - 1);
        out->name[VFS_MAX_NAME - 1] = '\0';
        out->inode = 1U;
        out->type = VFS_TYPE_FILE;
        return true;
    }
    pcb_t *procs[PROCESS_MAX_PROCS];
    uint32_t count = process_list(procs, PROCESS_MAX_PROCS);
    uint32_t pidx = index - 1U;
    if (pidx >= count)
    {
        return false;
    }
    snprintf(out->name, VFS_MAX_NAME, "%u", procs[pidx]->pid);
    out->inode = procs[pidx]->pid + 10U;
    out->type = VFS_TYPE_FILE;
    return true;
}

static vfs_node_t *procfs_finddir(vfs_node_t *node, const char *name)
{
    if (node == NULL || name == NULL || node->type != VFS_TYPE_DIR)
    {
        return NULL;
    }
    if (strcmp(name, "status") == 0)
    {
        return procfs_make_node("status", 1U, VFS_TYPE_FILE);
    }
    bool ok = false;
    uint32_t pid = parse_uint(name, &ok);
    if (ok && process_get_by_pid(pid) != NULL)
    {
        return procfs_make_node(name, pid + 10U, VFS_TYPE_FILE);
    }
    return NULL;
}

static const vfs_node_ops_t procfs_ops = {
    .open = NULL,
    .close = NULL,
    .read = procfs_read,
    .write = NULL,
    .readdir = procfs_readdir,
    .finddir = procfs_finddir,
    .create = NULL,
    .mkdir = NULL,
    .unlink = NULL,
    .stat = NULL,
    .chmod = NULL,
    .chown = NULL,
    .sync = NULL,
};

static bool procfs_mount(blkdev_t *dev, vfs_node_t **root_out)
{
    (void)dev;
    *root_out = procfs_make_node("process", 0U, VFS_TYPE_DIR);
    if (*root_out == NULL)
    {
        return false;
    }
    klog_ok("procfs", "Mounted virtual /process filesystem");
    return true;
}

static const vfs_fs_t procfs_fs = {
    .name = "procfs",
    .mount = procfs_mount,
    .unmount = NULL,
};

void procfs_register(void)
{
    vfs_register_fs(&procfs_fs);
}
