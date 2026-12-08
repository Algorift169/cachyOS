#include "fs/vfs.h"
#include "kernel/cudo_auth.h"
#include "kernel/log.h"
#include "kernel/session.h"
#include "lib/string.h"
#include "mm/heap.h"

typedef struct
{
    char mountpoint[VFS_MAX_PATH];
    const vfs_fs_t *fs;
    vfs_node_t *root;
    bool active;
} vfs_mount_entry_t;

typedef struct
{
    vfs_node_t *node;
    uint32_t offset;
    uint32_t flags;
    bool in_use;
} vfs_fd_t;

static const vfs_fs_t *fs_registry[VFS_MAX_FS_TYPES];
static uint32_t fs_registry_count = 0;
static vfs_mount_entry_t mounts[VFS_MAX_MOUNTS];
static vfs_fd_t fd_table[VFS_MAX_FDS];

bool vfs_init(void)
{
    memset(fs_registry, 0, sizeof(fs_registry));
    memset(mounts, 0, sizeof(mounts));
    memset(fd_table, 0, sizeof(fd_table));
    fs_registry_count = 0;
    klog_ok("vfs", "Virtual Filesystem initialized");
    return true;
}

bool vfs_register_fs(const vfs_fs_t *fs)
{
    if (fs == NULL || fs->name == NULL || fs->mount == NULL)
    {
        return false;
    }
    if (fs_registry_count >= VFS_MAX_FS_TYPES)
    {
        return false;
    }
    fs_registry[fs_registry_count++] = fs;
    klog_info("vfs", "Registered filesystem '%s'", fs->name);
    return true;
}

bool vfs_mount(const char *fs_name, const char *mountpoint, blkdev_t *dev)
{
    if (fs_name == NULL || mountpoint == NULL || mountpoint[0] != '/')
    {
        return false;
    }

    const vfs_fs_t *fs = NULL;
    for (uint32_t i = 0; i < fs_registry_count; i++)
    {
        if (strcmp(fs_registry[i]->name, fs_name) == 0)
        {
            fs = fs_registry[i];
            break;
        }
    }
    if (fs == NULL)
    {
        klog_error("vfs", "Unknown filesystem '%s'", fs_name);
        return false;
    }

    int slot = -1;
    for (int i = 0; i < VFS_MAX_MOUNTS; i++)
    {
        if (!mounts[i].active && slot < 0)
        {
            slot = i;
        }
        if (mounts[i].active && strcmp(mounts[i].mountpoint, mountpoint) == 0)
        {
            klog_error("vfs", "Mountpoint '%s' already mounted", mountpoint);
            return false;
        }
    }
    if (slot < 0)
    {
        return false;
    }

    vfs_node_t *root = NULL;
    if (!fs->mount(dev, &root) || root == NULL)
    {
        klog_error("vfs", "Failed to mount '%s' at '%s'", fs_name, mountpoint);
        return false;
    }

    strncpy(mounts[slot].mountpoint, mountpoint, VFS_MAX_PATH - 1);
    mounts[slot].mountpoint[VFS_MAX_PATH - 1] = '\0';
    mounts[slot].fs = fs;
    mounts[slot].root = root;
    mounts[slot].active = true;

    klog_ok("vfs", "Mounted '%s' at '%s'", fs_name, mountpoint);
    return true;
}

static vfs_mount_entry_t *find_mount_for_path(const char *path, const char **rel_out)
{
    if (path == NULL || path[0] != '/')
    {
        return NULL;
    }

    vfs_mount_entry_t *best = NULL;
    size_t best_len = 0;

    for (int i = 0; i < VFS_MAX_MOUNTS; i++)
    {
        if (!mounts[i].active)
        {
            continue;
        }
        const char *mp = mounts[i].mountpoint;
        size_t mplen = strlen(mp);

        if (strcmp(mp, "/") == 0)
        {
            if (best == NULL)
            {
                best = &mounts[i];
                best_len = 1;
            }
        }
        else if (strncmp(path, mp, mplen) == 0 && (path[mplen] == '\0' || path[mplen] == '/'))
        {
            if (mplen > best_len)
            {
                best = &mounts[i];
                best_len = mplen;
            }
        }
    }

    if (best != NULL && rel_out != NULL)
    {
        if (strcmp(best->mountpoint, "/") == 0)
        {
            *rel_out = path + 1;
        }
        else
        {
            const char *r = path + best_len;
            if (*r == '/')
            {
                r++;
            }
            *rel_out = r;
        }
    }
    return best;
}

static vfs_node_t *traverse_rel(vfs_node_t *start, const char *rel)
{
    vfs_node_t *curr = start;
    char comp[VFS_MAX_NAME];

    while (*rel != '\0')
    {
        while (*rel == '/')
        {
            rel++;
        }
        if (*rel == '\0')
        {
            break;
        }
        size_t len = 0;
        while (*rel != '\0' && *rel != '/')
        {
            if (len + 1U < sizeof(comp))
            {
                comp[len++] = *rel;
            }
            rel++;
        }
        comp[len] = '\0';

        if (strcmp(comp, ".") == 0)
        {
            continue;
        }
        if (curr->type != VFS_TYPE_DIR || curr->ops == NULL || curr->ops->finddir == NULL)
        {
            return NULL;
        }
        curr = curr->ops->finddir(curr, comp);
        if (curr == NULL)
        {
            return NULL;
        }
    }
    return curr;
}

static bool vfs_protected_path(const char *path)
{
    if (path == NULL)
        return false;
    return strncmp(path, "/system", 7U) == 0 || strncmp(path, "/boot", 5U) == 0 ||
           strncmp(path, "/cudo", 5U) == 0 || strncmp(path, "/recovery", 9U) == 0;
}

#ifndef CACHYOS_TEST_MODE
static bool vfs_require_protected_authorization(const char *path)
{
    if (!vfs_protected_path(path))
        return true;
    if (!session_active())
        return true; /* Kernel/rootfs initialization */
    if (!session_is_root())
        return false;
    return cudo_session_authorized();
}
#else
static bool vfs_require_protected_authorization(const char *path)
{
    (void)path;
    return true;
}
#endif

static const char *vfs_normalize_alias(const char *path, char *buf, size_t buf_size)
{
    if (path == NULL)
    {
        return NULL;
    }
    if (strcmp(path, "/user") == 0)
    {
        strncpy(buf, "/users", buf_size - 1U);
        buf[buf_size - 1U] = '\0';
        return buf;
    }
    if (strncmp(path, "/user/", 6U) == 0)
    {
        size_t rest_len = strlen(path + 5U);
        if (6U + rest_len < buf_size)
        {
            memcpy(buf, "/users", 6U);
            memcpy(buf + 6U, path + 5U, rest_len + 1U);
            return buf;
        }
    }
    return path;
}

vfs_node_t *vfs_resolve_path(const char *path)
{
    char alias_buf[VFS_MAX_PATH];
    const char *norm = vfs_normalize_alias(path, alias_buf, sizeof(alias_buf));
    const char *rel = NULL;
    vfs_mount_entry_t *m = find_mount_for_path(norm, &rel);
    if (m == NULL)
    {
        return NULL;
    }
    return traverse_rel(m->root, rel);
}

static bool split_parent_and_name(const char *path, vfs_node_t **parent_out, char *name_out)
{
    char alias_buf[VFS_MAX_PATH];
    path = vfs_normalize_alias(path, alias_buf, sizeof(alias_buf));
    if (path == NULL || path[0] != '/')
    {
        return false;
    }
    const char *last_slash = strrchr(path, '/');
    if (last_slash == NULL || *(last_slash + 1) == '\0')
    {
        return false;
    }

    strncpy(name_out, last_slash + 1, VFS_MAX_NAME - 1);
    name_out[VFS_MAX_NAME - 1] = '\0';

    if (last_slash == path)
    {
        *parent_out = vfs_resolve_path("/");
    }
    else
    {
        char parent_path[VFS_MAX_PATH];
        size_t plen = (size_t)(last_slash - path);
        if (plen >= sizeof(parent_path))
        {
            return false;
        }
        memcpy(parent_path, path, plen);
        parent_path[plen] = '\0';
        *parent_out = vfs_resolve_path(parent_path);
    }
    return (*parent_out != NULL && (*parent_out)->type == VFS_TYPE_DIR);
}

static uint32_t current_uid = 0U;
static uint32_t current_gid = 0U;

void vfs_set_credentials(uint32_t uid, uint32_t gid)
{
    current_uid = uid;
    current_gid = gid;
}

uint32_t vfs_get_uid(void)
{
    return current_uid;
}

uint32_t vfs_get_gid(void)
{
    return current_gid;
}

bool vfs_check_access(const vfs_node_t *node, uint32_t req_mask)
{
    if (node == NULL)
    {
        return false;
    }
    if (current_uid == 0U)
    {
        return true;
    }
    uint32_t perms;
    if (node->uid == current_uid)
    {
        perms = (node->mode >> 6) & 0x7U;
    }
    else if (node->gid == current_gid)
    {
        perms = (node->mode >> 3) & 0x7U;
    }
    else
    {
        perms = node->mode & 0x7U;
    }
    return (perms & req_mask) == req_mask;
}

int vfs_open(const char *path, uint32_t flags)
{
    uint32_t writes = VFS_O_WRONLY | VFS_O_RDWR | VFS_O_CREAT | VFS_O_TRUNC | VFS_O_APPEND;
    if ((flags & writes) != 0U && !vfs_require_protected_authorization(path))
        return -1;
    vfs_node_t *node = vfs_resolve_path(path);
    if (node == NULL && (flags & VFS_O_CREAT) != 0U)
    {
        vfs_node_t *parent = NULL;
        char name[VFS_MAX_NAME];
        if (!split_parent_and_name(path, &parent, name))
        {
            return -1;
        }
        if (!vfs_check_access(parent, 2U))
        {
            return -1;
        }
        if (parent->ops == NULL || parent->ops->create == NULL)
        {
            return -1;
        }
        node = parent->ops->create(parent, name, VFS_TYPE_FILE);
    }
    if (node == NULL)
    {
        return -1;
    }

    uint32_t req = 0U;
    uint32_t rw = flags & VFS_O_RDWR;
    if (rw == VFS_O_RDONLY || rw == VFS_O_RDWR)
    {
        req |= 4U;
    }
    if (rw == VFS_O_WRONLY || rw == VFS_O_RDWR || (flags & VFS_O_TRUNC) != 0U ||
        (flags & VFS_O_APPEND) != 0U)
    {
        req |= 2U;
    }
    if (req != 0U && !vfs_check_access(node, req))
    {
        return -1;
    }

    if (node->ops != NULL && node->ops->open != NULL)
    {
        if (!node->ops->open(node, flags))
        {
            return -1;
        }
    }

    for (int fd = 3; fd < VFS_MAX_FDS; fd++)
    {
        if (!fd_table[fd].in_use)
        {
            fd_table[fd].node = node;
            fd_table[fd].flags = flags;
            fd_table[fd].offset = (flags & VFS_O_APPEND) ? node->size : 0U;
            fd_table[fd].in_use = true;
            node->refcount++;
            return fd;
        }
    }
    return -1;
}

int vfs_close(int fd)
{
    if (fd < 0 || fd >= VFS_MAX_FDS || !fd_table[fd].in_use)
    {
        return -1;
    }
    vfs_node_t *node = fd_table[fd].node;
    if (node != NULL)
    {
        if (node->refcount > 0U)
        {
            node->refcount--;
        }
        if (node->ops != NULL && node->ops->close != NULL)
        {
            node->ops->close(node);
        }
    }
    fd_table[fd].in_use = false;
    fd_table[fd].node = NULL;
    fd_table[fd].offset = 0U;
    return 0;
}

int32_t vfs_read(int fd, void *buf, uint32_t size)
{
    if (fd < 0 || fd >= VFS_MAX_FDS || !fd_table[fd].in_use || buf == NULL)
    {
        return -1;
    }
    vfs_node_t *node = fd_table[fd].node;
    if (node == NULL || node->ops == NULL || node->ops->read == NULL)
    {
        return -1;
    }
    int32_t n = node->ops->read(node, fd_table[fd].offset, size, buf);
    if (n > 0)
    {
        fd_table[fd].offset += (uint32_t)n;
    }
    return n;
}

int32_t vfs_write(int fd, const void *buf, uint32_t size)
{
    if (fd < 0 || fd >= VFS_MAX_FDS || !fd_table[fd].in_use || buf == NULL)
    {
        return -1;
    }
    vfs_node_t *node = fd_table[fd].node;
    if (node == NULL || node->ops == NULL || node->ops->write == NULL)
    {
        return -1;
    }
    int32_t n = node->ops->write(node, fd_table[fd].offset, size, buf);
    if (n > 0)
    {
        fd_table[fd].offset += (uint32_t)n;
    }
    return n;
}

int32_t vfs_seek(int fd, int32_t offset, int whence)
{
    if (fd < 0 || fd >= VFS_MAX_FDS || !fd_table[fd].in_use)
    {
        return -1;
    }
    int32_t base = 0;
    if (whence == VFS_SEEK_SET)
    {
        base = 0;
    }
    else if (whence == VFS_SEEK_CUR)
    {
        base = (int32_t)fd_table[fd].offset;
    }
    else if (whence == VFS_SEEK_END)
    {
        base = (int32_t)fd_table[fd].node->size;
    }
    else
    {
        return -1;
    }

    int32_t new_off = base + offset;
    if (new_off < 0)
    {
        return -1;
    }
    fd_table[fd].offset = (uint32_t)new_off;
    return new_off;
}

bool vfs_readdir(const char *path, uint32_t index, vfs_dirent_t *out)
{
    if (out == NULL)
    {
        return false;
    }
    vfs_node_t *dir = vfs_resolve_path(path);
    if (dir == NULL || dir->type != VFS_TYPE_DIR || dir->ops == NULL || dir->ops->readdir == NULL)
    {
        return false;
    }
    return dir->ops->readdir(dir, index, out);
}

bool vfs_mkdir(const char *path)
{
    if (!vfs_require_protected_authorization(path))
        return false;
    vfs_node_t *parent = NULL;
    char name[VFS_MAX_NAME];
    if (!split_parent_and_name(path, &parent, name))
    {
        return false;
    }
    if (!vfs_check_access(parent, 2U))
    {
        return false;
    }
    if (parent->ops == NULL || parent->ops->mkdir == NULL)
    {
        return false;
    }
    return parent->ops->mkdir(parent, name);
}

bool vfs_unlink(const char *path)
{
    if (!vfs_require_protected_authorization(path))
        return false;
    vfs_node_t *parent = NULL;
    char name[VFS_MAX_NAME];
    if (!split_parent_and_name(path, &parent, name))
    {
        return false;
    }
    if (!vfs_check_access(parent, 2U))
    {
        return false;
    }
    if (parent->ops == NULL || parent->ops->unlink == NULL)
    {
        return false;
    }
    return parent->ops->unlink(parent, name);
}

bool vfs_stat(const char *path, vfs_stat_t *st)
{
    if (st == NULL)
    {
        return false;
    }
    vfs_node_t *node = vfs_resolve_path(path);
    if (node == NULL)
    {
        return false;
    }
    if (node->ops != NULL && node->ops->stat != NULL)
    {
        return node->ops->stat(node, st);
    }
    st->inode = node->inode;
    st->type = node->type;
    st->size = node->size;
    st->mode = node->mode;
    st->uid = node->uid;
    st->gid = node->gid;
    st->blocks = (node->size + 4095U) / 4096U;
    return true;
}

bool vfs_chmod(const char *path, uint32_t mode)
{
    vfs_node_t *node = vfs_resolve_path(path);
    if (node == NULL)
    {
        return false;
    }
    if (current_uid != 0U && node->uid != current_uid)
    {
        return false;
    }
    node->mode = mode & 0777U;
    if (node->ops != NULL && node->ops->chmod != NULL)
    {
        return node->ops->chmod(node, node->mode);
    }
    return true;
}

bool vfs_chown(const char *path, uint32_t uid, uint32_t gid)
{
    if (current_uid != 0U)
    {
        return false;
    }
    vfs_node_t *node = vfs_resolve_path(path);
    if (node == NULL)
    {
        return false;
    }
    node->uid = uid;
    node->gid = gid;
    if (node->ops != NULL && node->ops->chown != NULL)
    {
        return node->ops->chown(node, uid, gid);
    }
    return true;
}

bool vfs_sync(const char *path)
{
    vfs_node_t *node = vfs_resolve_path(path != NULL ? path : "/");
    if (node == NULL)
    {
        return false;
    }
    if (node->ops != NULL && node->ops->sync != NULL)
    {
        return node->ops->sync(node);
    }
    return true;
}
