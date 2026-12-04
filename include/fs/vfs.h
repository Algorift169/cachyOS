#ifndef FS_VFS_H
#define FS_VFS_H

#include "drivers/blkdev.h"
#include <stdbool.h>
#include <stdint.h>

#define VFS_MAX_NAME      64
#define VFS_MAX_PATH      256
#define VFS_MAX_FS_TYPES  8
#define VFS_MAX_MOUNTS    8
#define VFS_MAX_FDS       64

/* Node types */
#define VFS_TYPE_FILE 1U
#define VFS_TYPE_DIR  2U
#define VFS_TYPE_DEV  3U

/* Open flags */
#define VFS_O_RDONLY 0x0001U
#define VFS_O_WRONLY 0x0002U
#define VFS_O_RDWR   0x0003U
#define VFS_O_CREAT  0x0100U
#define VFS_O_TRUNC  0x0200U
#define VFS_O_APPEND 0x0400U

/* Seek whence */
#define VFS_SEEK_SET 0
#define VFS_SEEK_CUR 1
#define VFS_SEEK_END 2

typedef struct vfs_node vfs_node_t;

typedef struct {
    uint32_t inode;
    uint32_t type;
    uint32_t size;
    uint32_t mode;
    uint32_t uid;
    uint32_t gid;
    uint32_t blocks;
} vfs_stat_t;

typedef struct {
    char name[VFS_MAX_NAME];
    uint32_t inode;
    uint32_t type;
} vfs_dirent_t;

typedef struct {
    bool (*open)(vfs_node_t *node, uint32_t flags);
    void (*close)(vfs_node_t *node);
    int32_t (*read)(vfs_node_t *node, uint32_t offset, uint32_t size,
                    void *buf);
    int32_t (*write)(vfs_node_t *node, uint32_t offset, uint32_t size,
                     const void *buf);
    bool (*readdir)(vfs_node_t *node, uint32_t index, vfs_dirent_t *out);
    vfs_node_t *(*finddir)(vfs_node_t *node, const char *name);
    vfs_node_t *(*create)(vfs_node_t *dir, const char *name, uint32_t type);
    bool (*mkdir)(vfs_node_t *dir, const char *name);
    bool (*unlink)(vfs_node_t *dir, const char *name);
    bool (*stat)(vfs_node_t *node, vfs_stat_t *st);
    bool (*chmod)(vfs_node_t *node, uint32_t mode);
    bool (*chown)(vfs_node_t *node, uint32_t uid, uint32_t gid);
    bool (*sync)(vfs_node_t *node);
} vfs_node_ops_t;

struct vfs_node {
    char name[VFS_MAX_NAME];
    uint32_t inode;
    uint32_t type;
    uint32_t size;
    uint32_t mode;
    uint32_t uid;
    uint32_t gid;
    const vfs_node_ops_t *ops;
    void *fs_data;
    void *priv;
    uint32_t refcount;
};

typedef struct {
    const char *name;
    bool (*mount)(blkdev_t *dev, vfs_node_t **root_out);
    void (*unmount)(vfs_node_t *root);
} vfs_fs_t;

bool vfs_init(void);
bool vfs_register_fs(const vfs_fs_t *fs);
bool vfs_mount(const char *fs_name, const char *mountpoint, blkdev_t *dev);
vfs_node_t *vfs_resolve_path(const char *path);

int vfs_open(const char *path, uint32_t flags);
int vfs_close(int fd);
int32_t vfs_read(int fd, void *buf, uint32_t size);
int32_t vfs_write(int fd, const void *buf, uint32_t size);
int32_t vfs_seek(int fd, int32_t offset, int whence);

bool vfs_readdir(const char *path, uint32_t index, vfs_dirent_t *out);
bool vfs_mkdir(const char *path);
bool vfs_unlink(const char *path);
bool vfs_stat(const char *path, vfs_stat_t *st);
bool vfs_chmod(const char *path, uint32_t mode);
bool vfs_chown(const char *path, uint32_t uid, uint32_t gid);
bool vfs_sync(const char *path);

void vfs_set_credentials(uint32_t uid, uint32_t gid);
uint32_t vfs_get_uid(void);
uint32_t vfs_get_gid(void);
bool vfs_check_access(const vfs_node_t *node, uint32_t req_mask);

#endif /* FS_VFS_H */
