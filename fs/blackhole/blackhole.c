#include "fs/blackhole.h"
#include "fs/vfs.h"
#include "kernel/log.h"
#include "kernel/service.h"
#include "lib/string.h"
#include "mm/heap.h"

static const vfs_node_ops_t blackhole_ops;

static vfs_node_t *blackhole_make_node(const char *name, uint32_t type) {
    vfs_node_t *node = (vfs_node_t *)kcalloc(1, sizeof(vfs_node_t));
    if (node == NULL) {
        return NULL;
    }
    strncpy(node->name, name, VFS_MAX_NAME - 1);
    node->name[VFS_MAX_NAME - 1] = '\0';
    node->inode = 1U;
    node->type = type;
    node->mode = (type == VFS_TYPE_DIR) ? 0777U : 0666U;
    node->ops = &blackhole_ops;
    return node;
}

static int32_t blackhole_read(vfs_node_t *node, uint32_t offset, uint32_t size,
                              void *buf) {
    (void)node;
    (void)offset;
    (void)size;
    (void)buf;
    return 0; /* Always EOF */
}

static int32_t blackhole_write(vfs_node_t *node, uint32_t offset, uint32_t size,
                               const void *buf) {
    (void)node;
    (void)offset;
    (void)buf;
    blackhole_service_record(size);
    return (int32_t)size; /* Discard all written bytes */
}

static vfs_node_t *blackhole_finddir(vfs_node_t *node, const char *name) {
    (void)node;
    if (name == NULL || name[0] == '\0') {
        return NULL;
    }
    return blackhole_make_node(name, VFS_TYPE_FILE);
}

static vfs_node_t *blackhole_create(vfs_node_t *dir, const char *name,
                                    uint32_t type) {
    (void)dir;
    (void)type;
    return blackhole_make_node(name, VFS_TYPE_FILE);
}

static const vfs_node_ops_t blackhole_ops = {
    .open = NULL,
    .close = NULL,
    .read = blackhole_read,
    .write = blackhole_write,
    .readdir = NULL,
    .finddir = blackhole_finddir,
    .create = blackhole_create,
    .mkdir = NULL,
    .unlink = NULL,
    .stat = NULL,
    .chmod = NULL,
    .chown = NULL,
    .sync = NULL,
};

static bool blackhole_mount(blkdev_t *dev, vfs_node_t **root_out) {
    (void)dev;
    *root_out = blackhole_make_node("blackhole", VFS_TYPE_DIR);
    if (*root_out == NULL) {
        return false;
    }
    klog_ok("blackhole", "Mounted discard interface at /blackhole");
    return true;
}

static const vfs_fs_t blackhole_fs = {
    .name = "blackhole",
    .mount = blackhole_mount,
    .unmount = NULL,
};

void blackhole_register(void) {
    vfs_register_fs(&blackhole_fs);
}
