#include "fs/ramfs.h"
#include "lib/string.h"
#include "mm/heap.h"

#define RAMFS_MAX_CHILDREN 64

typedef struct ramfs_node
{
    vfs_node_t vfs;
    uint8_t *data;
    uint32_t capacity;
    struct ramfs_node *children[RAMFS_MAX_CHILDREN];
    uint32_t child_count;
} ramfs_node_t;

static uint32_t ramfs_next_inode = 1;
static const vfs_node_ops_t ramfs_ops;

static ramfs_node_t *ramfs_alloc_node(const char *name, uint32_t type)
{
    ramfs_node_t *rn = (ramfs_node_t *)kcalloc(1, sizeof(ramfs_node_t));
    if (rn == NULL)
    {
        return NULL;
    }
    strncpy(rn->vfs.name, name, VFS_MAX_NAME - 1);
    rn->vfs.name[VFS_MAX_NAME - 1] = '\0';
    rn->vfs.inode = ramfs_next_inode++;
    rn->vfs.type = type;
    rn->vfs.mode = (type == VFS_TYPE_DIR) ? 0755U : 0644U;
    rn->vfs.ops = &ramfs_ops;
    rn->vfs.priv = rn;
    return rn;
}

static bool ramfs_open(vfs_node_t *node, uint32_t flags)
{
    ramfs_node_t *rn = (ramfs_node_t *)node->priv;
    if ((flags & VFS_O_TRUNC) != 0U && node->type == VFS_TYPE_FILE)
    {
        node->size = 0U;
        if (rn->data != NULL)
        {
            memset(rn->data, 0, rn->capacity);
        }
    }
    return true;
}

static void ramfs_close(vfs_node_t *node)
{
    (void)node;
}

static int32_t ramfs_read(vfs_node_t *node, uint32_t offset, uint32_t size, void *buf)
{
    if (node->type != VFS_TYPE_FILE)
    {
        return -1;
    }
    ramfs_node_t *rn = (ramfs_node_t *)node->priv;
    if (offset >= node->size)
    {
        return 0;
    }
    uint32_t avail = node->size - offset;
    uint32_t to_read = (size < avail) ? size : avail;
    if (to_read > 0U && rn->data != NULL)
    {
        memcpy(buf, rn->data + offset, to_read);
    }
    return (int32_t)to_read;
}

static int32_t ramfs_write(vfs_node_t *node, uint32_t offset, uint32_t size, const void *buf)
{
    if (node->type != VFS_TYPE_FILE)
    {
        return -1;
    }
    ramfs_node_t *rn = (ramfs_node_t *)node->priv;
    uint32_t end = offset + size;
    if (end > rn->capacity)
    {
        uint32_t new_cap = (end + 255U) & ~255U;
        uint8_t *new_data = (uint8_t *)krealloc(rn->data, new_cap);
        if (new_data == NULL)
        {
            return -1;
        }
        if (new_cap > rn->capacity)
        {
            memset(new_data + rn->capacity, 0, new_cap - rn->capacity);
        }
        rn->data = new_data;
        rn->capacity = new_cap;
    }
    memcpy(rn->data + offset, buf, size);
    if (end > node->size)
    {
        node->size = end;
    }
    return (int32_t)size;
}

static bool ramfs_readdir(vfs_node_t *node, uint32_t index, vfs_dirent_t *out)
{
    if (node->type != VFS_TYPE_DIR)
    {
        return false;
    }
    ramfs_node_t *rn = (ramfs_node_t *)node->priv;
    if (index >= rn->child_count)
    {
        return false;
    }
    ramfs_node_t *child = rn->children[index];
    strncpy(out->name, child->vfs.name, VFS_MAX_NAME - 1);
    out->name[VFS_MAX_NAME - 1] = '\0';
    out->inode = child->vfs.inode;
    out->type = child->vfs.type;
    return true;
}

static vfs_node_t *ramfs_finddir(vfs_node_t *node, const char *name)
{
    if (node->type != VFS_TYPE_DIR)
    {
        return NULL;
    }
    ramfs_node_t *rn = (ramfs_node_t *)node->priv;
    for (uint32_t i = 0; i < rn->child_count; i++)
    {
        if (strcmp(rn->children[i]->vfs.name, name) == 0)
        {
            return &rn->children[i]->vfs;
        }
    }
    return NULL;
}

static vfs_node_t *ramfs_create(vfs_node_t *dir, const char *name, uint32_t type)
{
    if (dir->type != VFS_TYPE_DIR)
    {
        return NULL;
    }
    ramfs_node_t *rn = (ramfs_node_t *)dir->priv;
    if (rn->child_count >= RAMFS_MAX_CHILDREN || ramfs_finddir(dir, name) != NULL)
    {
        return NULL;
    }
    ramfs_node_t *child = ramfs_alloc_node(name, type);
    if (child == NULL)
    {
        return NULL;
    }
    rn->children[rn->child_count++] = child;
    return &child->vfs;
}

static bool ramfs_mkdir(vfs_node_t *dir, const char *name)
{
    return ramfs_create(dir, name, VFS_TYPE_DIR) != NULL;
}

static bool ramfs_unlink(vfs_node_t *dir, const char *name)
{
    if (dir->type != VFS_TYPE_DIR)
    {
        return false;
    }
    ramfs_node_t *rn = (ramfs_node_t *)dir->priv;
    for (uint32_t i = 0; i < rn->child_count; i++)
    {
        if (strcmp(rn->children[i]->vfs.name, name) == 0)
        {
            ramfs_node_t *victim = rn->children[i];
            if (victim->vfs.type == VFS_TYPE_DIR && victim->child_count > 0U)
            {
                return false;
            }
            if (victim->data != NULL)
            {
                kfree(victim->data);
            }
            kfree(victim);
            for (uint32_t j = i; j + 1U < rn->child_count; j++)
            {
                rn->children[j] = rn->children[j + 1U];
            }
            rn->child_count--;
            return true;
        }
    }
    return false;
}

static bool ramfs_stat(vfs_node_t *node, vfs_stat_t *st)
{
    st->inode = node->inode;
    st->type = node->type;
    st->size = node->size;
    st->mode = node->mode;
    st->blocks = (node->size + 4095U) / 4096U;
    return true;
}

static const vfs_node_ops_t ramfs_ops = {
    .open = ramfs_open,
    .close = ramfs_close,
    .read = ramfs_read,
    .write = ramfs_write,
    .readdir = ramfs_readdir,
    .finddir = ramfs_finddir,
    .create = ramfs_create,
    .mkdir = ramfs_mkdir,
    .unlink = ramfs_unlink,
    .stat = ramfs_stat,
};

static bool ramfs_mount(blkdev_t *dev, vfs_node_t **root_out)
{
    (void)dev;
    ramfs_node_t *root = ramfs_alloc_node("/", VFS_TYPE_DIR);
    if (root == NULL)
    {
        return false;
    }
    *root_out = &root->vfs;
    return true;
}

static const vfs_fs_t ramfs_fs = {
    .name = "ramfs",
    .mount = ramfs_mount,
    .unmount = NULL,
};

void ramfs_register(void)
{
    vfs_register_fs(&ramfs_fs);
}
