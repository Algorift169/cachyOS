#define __CACHYOS_KERNEL__
#include "fs/cfs.h"
#include "drivers/blkdev.h"
#include "fs/vfs.h"
#include "kernel/log.h"
#include "lib/string.h"
#include "mm/heap.h"

_Static_assert(sizeof(cfs_superblock_t) == 64, "cfs_superblock_t must be 64 bytes");
_Static_assert(sizeof(cfs_disk_inode_t) == 64, "cfs_disk_inode_t must be 64 bytes");
_Static_assert(sizeof(cfs_disk_dirent_t) == 64, "cfs_disk_dirent_t must be 64 bytes");

typedef struct
{
    blkdev_t *dev;
    cfs_superblock_t sb;
    uint8_t *bitmap;
    uint32_t bitmap_bytes;
} cfs_fs_state_t;

typedef struct
{
    vfs_node_t vfs;
    cfs_fs_state_t *state;
    cfs_disk_inode_t disk_inode;
} cfs_node_t;

static const vfs_node_ops_t cfs_ops;

static bool cfs_read_block(cfs_fs_state_t *st, uint32_t block_idx, void *buf)
{
    if (block_idx >= st->sb.total_blocks)
    {
        return false;
    }
    return blkdev_read(st->dev, block_idx * CFS_SECTORS_PER_BLOCK, CFS_SECTORS_PER_BLOCK, buf);
}

static bool cfs_write_block(cfs_fs_state_t *st, uint32_t block_idx, const void *buf)
{
    if (block_idx >= st->sb.total_blocks)
    {
        return false;
    }
    return blkdev_write(st->dev, block_idx * CFS_SECTORS_PER_BLOCK, CFS_SECTORS_PER_BLOCK, buf);
}

static bool cfs_sync_superblock(cfs_fs_state_t *st)
{
    uint8_t blk[CFS_BLOCK_SIZE];
    memset(blk, 0, sizeof(blk));
    st->sb.checksum = cfs_compute_sb_checksum(&st->sb);
    memcpy(blk, &st->sb, sizeof(cfs_superblock_t));
    return cfs_write_block(st, 0, blk);
}

static bool cfs_sync_bitmap(cfs_fs_state_t *st)
{
    for (uint32_t i = 0; i < st->sb.bitmap_blocks; i++)
    {
        if (!cfs_write_block(st, st->sb.bitmap_start + i, st->bitmap + i * CFS_BLOCK_SIZE))
        {
            return false;
        }
    }
    return true;
}

static int32_t cfs_alloc_block(cfs_fs_state_t *st)
{
    for (uint32_t b = st->sb.data_start; b < st->sb.total_blocks; b++)
    {
        uint32_t byte = b >> 3U;
        uint8_t bit = (uint8_t)(1U << (b & 7U));
        if ((st->bitmap[byte] & bit) == 0U)
        {
            st->bitmap[byte] |= bit;
            if (st->sb.free_blocks > 0U)
            {
                st->sb.free_blocks--;
            }
            if (!cfs_sync_bitmap(st) || !cfs_sync_superblock(st))
            {
                return -1;
            }
            uint8_t zero[CFS_BLOCK_SIZE];
            memset(zero, 0, sizeof(zero));
            if (!cfs_write_block(st, b, zero))
            {
                return -1;
            }
            return (int32_t)b;
        }
    }
    return -1;
}

static void cfs_free_block(cfs_fs_state_t *st, uint32_t block_idx)
{
    if (block_idx < st->sb.data_start || block_idx >= st->sb.total_blocks)
    {
        return;
    }
    uint32_t byte = block_idx >> 3U;
    uint8_t bit = (uint8_t)(1U << (block_idx & 7U));
    if (st->bitmap[byte] & bit)
    {
        st->bitmap[byte] &= (uint8_t)~bit;
        st->sb.free_blocks++;
        (void)cfs_sync_bitmap(st);
        (void)cfs_sync_superblock(st);
    }
}

static bool cfs_read_inode(cfs_fs_state_t *st, uint32_t ino, cfs_disk_inode_t *out)
{
    if (ino >= st->sb.total_inodes)
    {
        return false;
    }
    uint32_t blk_off = ino / CFS_INODES_PER_BLOCK;
    uint32_t idx = ino % CFS_INODES_PER_BLOCK;
    uint8_t blk[CFS_BLOCK_SIZE];
    if (!cfs_read_block(st, st->sb.inode_table_start + blk_off, blk))
    {
        return false;
    }
    memcpy(out, blk + idx * sizeof(cfs_disk_inode_t), sizeof(cfs_disk_inode_t));
    return true;
}

static bool cfs_write_inode(cfs_fs_state_t *st, uint32_t ino, const cfs_disk_inode_t *in)
{
    if (ino >= st->sb.total_inodes)
    {
        return false;
    }
    if (ino == st->sb.root_inode && in->type != CFS_TYPE_DIR)
    {
        return false;
    }
    uint32_t blk_off = ino / CFS_INODES_PER_BLOCK;
    uint32_t idx = ino % CFS_INODES_PER_BLOCK;
    uint8_t blk[CFS_BLOCK_SIZE];
    if (!cfs_read_block(st, st->sb.inode_table_start + blk_off, blk))
    {
        return false;
    }
    memcpy(blk + idx * sizeof(cfs_disk_inode_t), in, sizeof(cfs_disk_inode_t));
    return cfs_write_block(st, st->sb.inode_table_start + blk_off, blk);
}

static int32_t cfs_alloc_inode(cfs_fs_state_t *st)
{
    cfs_disk_inode_t tmp;
    for (uint32_t i = 0; i < st->sb.total_inodes; i++)
    {
        if (i == st->sb.root_inode)
        {
            continue;
        }
        if (cfs_read_inode(st, i, &tmp) && tmp.type == CFS_TYPE_FREE)
        {
            if (st->sb.free_inodes > 0U)
            {
                st->sb.free_inodes--;
                (void)cfs_sync_superblock(st);
            }
            return (int32_t)i;
        }
    }
    return -1;
}

static vfs_node_t *cfs_make_vfs_node(cfs_fs_state_t *st, const char *name, uint32_t ino,
                                     const cfs_disk_inode_t *di)
{
    cfs_node_t *cn = (cfs_node_t *)kcalloc(1, sizeof(cfs_node_t));
    if (cn == NULL)
    {
        return NULL;
    }
    strncpy(cn->vfs.name, name, VFS_MAX_NAME - 1);
    cn->vfs.name[VFS_MAX_NAME - 1] = '\0';
    cn->vfs.inode = ino;
    cn->vfs.type = (di->type == CFS_TYPE_DIR) ? VFS_TYPE_DIR : VFS_TYPE_FILE;
    cn->vfs.size = di->size;
    cn->vfs.mode = di->mode;
    cn->vfs.uid = di->uid;
    cn->vfs.gid = di->gid;
    cn->vfs.ops = &cfs_ops;
    cn->vfs.priv = cn;
    cn->state = st;
    memcpy(&cn->disk_inode, di, sizeof(cfs_disk_inode_t));
    return &cn->vfs;
}

static bool cfs_open(vfs_node_t *node, uint32_t flags)
{
    cfs_node_t *cn = (cfs_node_t *)node->priv;
    if ((flags & VFS_O_TRUNC) != 0U && node->type == VFS_TYPE_FILE)
    {
        for (uint32_t i = 0; i < CFS_DIRECT_BLOCKS; i++)
        {
            if (cn->disk_inode.direct[i] != 0U)
            {
                cfs_free_block(cn->state, cn->disk_inode.direct[i]);
                cn->disk_inode.direct[i] = 0U;
            }
        }
        cn->disk_inode.size = 0U;
        cn->disk_inode.blocks_used = 0U;
        node->size = 0U;
        return cfs_write_inode(cn->state, node->inode, &cn->disk_inode);
    }
    return true;
}

static void cfs_close(vfs_node_t *node)
{
    (void)node;
}

static int32_t cfs_read(vfs_node_t *node, uint32_t offset, uint32_t size, void *buf)
{
    if (node->type != VFS_TYPE_FILE)
    {
        return -1;
    }
    cfs_node_t *cn = (cfs_node_t *)node->priv;
    if (offset >= cn->disk_inode.size)
    {
        return 0;
    }
    uint32_t avail = cn->disk_inode.size - offset;
    uint32_t to_read = (size < avail) ? size : avail;
    uint32_t done = 0U;
    uint8_t blk[CFS_BLOCK_SIZE];

    while (done < to_read)
    {
        uint32_t cur_off = offset + done;
        uint32_t blk_idx = cur_off / CFS_BLOCK_SIZE;
        uint32_t in_blk = cur_off % CFS_BLOCK_SIZE;
        if (blk_idx >= CFS_DIRECT_BLOCKS)
        {
            break;
        }
        uint32_t disk_blk = cn->disk_inode.direct[blk_idx];
        uint32_t chunk = CFS_BLOCK_SIZE - in_blk;
        if (chunk > to_read - done)
        {
            chunk = to_read - done;
        }
        if (disk_blk == 0U)
        {
            memset((uint8_t *)buf + done, 0, chunk);
        }
        else
        {
            if (!cfs_read_block(cn->state, disk_blk, blk))
            {
                return -1;
            }
            memcpy((uint8_t *)buf + done, blk + in_blk, chunk);
        }
        done += chunk;
    }
    return (int32_t)done;
}

static int32_t cfs_write(vfs_node_t *node, uint32_t offset, uint32_t size, const void *buf)
{
    if (node->type != VFS_TYPE_FILE)
    {
        return -1;
    }
    cfs_node_t *cn = (cfs_node_t *)node->priv;
    uint32_t max_file_size = CFS_DIRECT_BLOCKS * CFS_BLOCK_SIZE;
    if (offset >= max_file_size)
    {
        return -1;
    }
    uint32_t to_write = size;
    if (offset + to_write > max_file_size)
    {
        to_write = max_file_size - offset;
    }

    uint32_t done = 0U;
    uint8_t blk[CFS_BLOCK_SIZE];

    while (done < to_write)
    {
        uint32_t cur_off = offset + done;
        uint32_t blk_idx = cur_off / CFS_BLOCK_SIZE;
        uint32_t in_blk = cur_off % CFS_BLOCK_SIZE;
        uint32_t chunk = CFS_BLOCK_SIZE - in_blk;
        if (chunk > to_write - done)
        {
            chunk = to_write - done;
        }

        if (cn->disk_inode.direct[blk_idx] == 0U)
        {
            int32_t nb = cfs_alloc_block(cn->state);
            if (nb < 0)
            {
                break;
            }
            cn->disk_inode.direct[blk_idx] = (uint32_t)nb;
            cn->disk_inode.blocks_used++;
            memset(blk, 0, sizeof(blk));
        }
        else
        {
            if (!cfs_read_block(cn->state, cn->disk_inode.direct[blk_idx], blk))
            {
                return -1;
            }
        }

        memcpy(blk + in_blk, (const uint8_t *)buf + done, chunk);
        if (!cfs_write_block(cn->state, cn->disk_inode.direct[blk_idx], blk))
        {
            return -1;
        }
        done += chunk;
    }

    if (offset + done > cn->disk_inode.size)
    {
        cn->disk_inode.size = offset + done;
        node->size = cn->disk_inode.size;
    }
    if (!cfs_write_inode(cn->state, node->inode, &cn->disk_inode))
    {
        return -1;
    }
    return (int32_t)done;
}

static bool cfs_readdir(vfs_node_t *node, uint32_t index, vfs_dirent_t *out)
{
    if (node->type != VFS_TYPE_DIR)
    {
        return false;
    }
    cfs_node_t *cn = (cfs_node_t *)node->priv;
    uint32_t seen = 0U;
    uint8_t blk[CFS_BLOCK_SIZE];

    for (uint32_t b = 0; b < CFS_DIRECT_BLOCKS; b++)
    {
        uint32_t disk_blk = cn->disk_inode.direct[b];
        if (disk_blk == 0U)
        {
            continue;
        }
        if (!cfs_read_block(cn->state, disk_blk, blk))
        {
            return false;
        }
        const cfs_disk_dirent_t *entries = (const cfs_disk_dirent_t *)blk;
        for (uint32_t e = 0; e < CFS_DIRENTS_PER_BLOCK; e++)
        {
            if (entries[e].type == CFS_TYPE_FREE)
            {
                continue;
            }
            if (seen == index)
            {
                strncpy(out->name, entries[e].name, VFS_MAX_NAME - 1);
                out->name[VFS_MAX_NAME - 1] = '\0';
                out->inode = entries[e].inode;
                out->type = (entries[e].type == CFS_TYPE_DIR) ? VFS_TYPE_DIR : VFS_TYPE_FILE;
                return true;
            }
            seen++;
        }
    }
    return false;
}

static vfs_node_t *cfs_finddir(vfs_node_t *node, const char *name)
{
    if (node->type != VFS_TYPE_DIR)
    {
        return NULL;
    }
    cfs_node_t *cn = (cfs_node_t *)node->priv;
    uint8_t blk[CFS_BLOCK_SIZE];

    for (uint32_t b = 0; b < CFS_DIRECT_BLOCKS; b++)
    {
        uint32_t disk_blk = cn->disk_inode.direct[b];
        if (disk_blk == 0U)
        {
            continue;
        }
        if (!cfs_read_block(cn->state, disk_blk, blk))
        {
            return NULL;
        }
        const cfs_disk_dirent_t *entries = (const cfs_disk_dirent_t *)blk;
        for (uint32_t e = 0; e < CFS_DIRENTS_PER_BLOCK; e++)
        {
            if (entries[e].type != CFS_TYPE_FREE && strcmp(entries[e].name, name) == 0)
            {
                cfs_disk_inode_t di;
                if (!cfs_read_inode(cn->state, entries[e].inode, &di))
                {
                    return NULL;
                }
                return cfs_make_vfs_node(cn->state, entries[e].name, entries[e].inode, &di);
            }
        }
    }
    return NULL;
}

static bool cfs_add_dirent(cfs_node_t *dir, const char *name, uint32_t ino, uint16_t type)
{
    uint8_t blk[CFS_BLOCK_SIZE];
    for (uint32_t b = 0; b < CFS_DIRECT_BLOCKS; b++)
    {
        if (dir->disk_inode.direct[b] == 0U)
        {
            int32_t nb = cfs_alloc_block(dir->state);
            if (nb < 0)
            {
                return false;
            }
            dir->disk_inode.direct[b] = (uint32_t)nb;
            dir->disk_inode.blocks_used++;
            dir->disk_inode.size += CFS_BLOCK_SIZE;
            dir->vfs.size = dir->disk_inode.size;
            (void)cfs_write_inode(dir->state, dir->vfs.inode, &dir->disk_inode);
        }
        if (!cfs_read_block(dir->state, dir->disk_inode.direct[b], blk))
        {
            return false;
        }
        cfs_disk_dirent_t *entries = (cfs_disk_dirent_t *)blk;
        for (uint32_t e = 0; e < CFS_DIRENTS_PER_BLOCK; e++)
        {
            if (entries[e].type == CFS_TYPE_FREE)
            {
                memset(&entries[e], 0, sizeof(cfs_disk_dirent_t));
                entries[e].inode = ino;
                entries[e].type = type;
                size_t nlen = strlen(name);
                if (nlen >= CFS_MAX_NAME)
                {
                    nlen = CFS_MAX_NAME - 1U;
                }
                entries[e].name_len = (uint16_t)nlen;
                memcpy(entries[e].name, name, nlen);
                entries[e].name[nlen] = '\0';
                return cfs_write_block(dir->state, dir->disk_inode.direct[b], blk);
            }
        }
    }
    return false;
}

static vfs_node_t *cfs_create(vfs_node_t *dir, const char *name, uint32_t type)
{
    if (dir->type != VFS_TYPE_DIR || strlen(name) == 0U || strlen(name) >= CFS_MAX_NAME)
    {
        return NULL;
    }
    if (cfs_finddir(dir, name) != NULL)
    {
        return NULL;
    }
    cfs_node_t *cdir = (cfs_node_t *)dir->priv;
    int32_t ino = cfs_alloc_inode(cdir->state);
    if (ino < 0)
    {
        return NULL;
    }

    cfs_disk_inode_t di;
    memset(&di, 0, sizeof(di));
    di.type = (type == VFS_TYPE_DIR) ? CFS_TYPE_DIR : CFS_TYPE_FILE;
    di.mode = (type == VFS_TYPE_DIR) ? 0755U : 0644U;
    di.uid = (uint16_t)vfs_get_uid();
    di.gid = (uint16_t)vfs_get_gid();

    if (!cfs_write_inode(cdir->state, (uint32_t)ino, &di))
    {
        return NULL;
    }
    if (!cfs_add_dirent(cdir, name, (uint32_t)ino, di.type))
    {
        di.type = CFS_TYPE_FREE;
        (void)cfs_write_inode(cdir->state, (uint32_t)ino, &di);
        return NULL;
    }
    return cfs_make_vfs_node(cdir->state, name, (uint32_t)ino, &di);
}

static bool cfs_mkdir(vfs_node_t *dir, const char *name)
{
    return cfs_create(dir, name, VFS_TYPE_DIR) != NULL;
}

static bool cfs_unlink(vfs_node_t *dir, const char *name)
{
    if (dir->type != VFS_TYPE_DIR)
    {
        return false;
    }
    cfs_node_t *cdir = (cfs_node_t *)dir->priv;
    uint8_t blk[CFS_BLOCK_SIZE];

    for (uint32_t b = 0; b < CFS_DIRECT_BLOCKS; b++)
    {
        uint32_t disk_blk = cdir->disk_inode.direct[b];
        if (disk_blk == 0U)
        {
            continue;
        }
        if (!cfs_read_block(cdir->state, disk_blk, blk))
        {
            return false;
        }
        cfs_disk_dirent_t *entries = (cfs_disk_dirent_t *)blk;
        for (uint32_t e = 0; e < CFS_DIRENTS_PER_BLOCK; e++)
        {
            if (entries[e].type != CFS_TYPE_FREE && strcmp(entries[e].name, name) == 0)
            {
                uint32_t target_ino = entries[e].inode;
                if (target_ino == cdir->state->sb.root_inode)
                {
                    return false;
                }
                cfs_disk_inode_t di;
                if (!cfs_read_inode(cdir->state, target_ino, &di))
                {
                    return false;
                }
                for (uint32_t d = 0; d < CFS_DIRECT_BLOCKS; d++)
                {
                    if (di.direct[d] != 0U)
                    {
                        cfs_free_block(cdir->state, di.direct[d]);
                    }
                }
                memset(&di, 0, sizeof(di));
                di.type = CFS_TYPE_FREE;
                (void)cfs_write_inode(cdir->state, target_ino, &di);
                cdir->state->sb.free_inodes++;
                (void)cfs_sync_superblock(cdir->state);

                memset(&entries[e], 0, sizeof(cfs_disk_dirent_t));
                return cfs_write_block(cdir->state, disk_blk, blk);
            }
        }
    }
    return false;
}

static bool cfs_stat(vfs_node_t *node, vfs_stat_t *st)
{
    cfs_node_t *cn = (cfs_node_t *)node->priv;
    st->inode = node->inode;
    st->type = node->type;
    st->size = cn->disk_inode.size;
    st->mode = cn->disk_inode.mode;
    st->uid = cn->disk_inode.uid;
    st->gid = cn->disk_inode.gid;
    st->blocks = cn->disk_inode.blocks_used;
    return true;
}

static bool cfs_chmod(vfs_node_t *node, uint32_t mode)
{
    cfs_node_t *cn = (cfs_node_t *)node->priv;
    cn->disk_inode.mode = (uint16_t)(mode & 0777U);
    node->mode = cn->disk_inode.mode;
    return cfs_write_inode(cn->state, node->inode, &cn->disk_inode);
}

static bool cfs_chown(vfs_node_t *node, uint32_t uid, uint32_t gid)
{
    cfs_node_t *cn = (cfs_node_t *)node->priv;
    cn->disk_inode.uid = (uint16_t)uid;
    cn->disk_inode.gid = (uint16_t)gid;
    node->uid = uid;
    node->gid = gid;
    return cfs_write_inode(cn->state, node->inode, &cn->disk_inode);
}

static bool cfs_sync(vfs_node_t *node)
{
    cfs_node_t *cn = (cfs_node_t *)node->priv;
    if (!cfs_write_inode(cn->state, node->inode, &cn->disk_inode))
    {
        return false;
    }
    return cfs_sync_superblock(cn->state);
}

static const vfs_node_ops_t cfs_ops = {
    .open = cfs_open,
    .close = cfs_close,
    .read = cfs_read,
    .write = cfs_write,
    .readdir = cfs_readdir,
    .finddir = cfs_finddir,
    .create = cfs_create,
    .mkdir = cfs_mkdir,
    .unlink = cfs_unlink,
    .stat = cfs_stat,
    .chmod = cfs_chmod,
    .chown = cfs_chown,
    .sync = cfs_sync,
};

static bool cfs_mount(blkdev_t *dev, vfs_node_t **root_out)
{
    if (dev == NULL)
    {
        klog_error("cfs", "Mount failed: block device is missing");
        return false;
    }
    if (dev->block_size != CFS_SECTOR_SIZE)
    {
        klog_error("cfs", "Mount failed: '%s' has block size %u (expected %u)", dev->name,
                   dev->block_size, CFS_SECTOR_SIZE);
        return false;
    }

    uint8_t blk0[CFS_BLOCK_SIZE];
    if (!blkdev_read(dev, 0, CFS_SECTORS_PER_BLOCK, blk0))
    {
        klog_error("cfs", "Failed to read superblock from '%s'", dev->name);
        return false;
    }

    cfs_superblock_t sb;
    memcpy(&sb, blk0, sizeof(cfs_superblock_t));

    if (sb.magic != CFS_MAGIC || sb.version != CFS_VERSION || sb.block_size != CFS_BLOCK_SIZE)
    {
        klog_error("cfs", "Invalid CFS magic/version on '%s'", dev->name);
        return false;
    }
    if (sb.checksum != cfs_compute_sb_checksum(&sb))
    {
        klog_error("cfs", "CFS superblock checksum mismatch on '%s'", dev->name);
        return false;
    }
    if (sb.bitmap_start < 1U || sb.inode_table_start < sb.bitmap_start + sb.bitmap_blocks ||
        sb.data_start < sb.inode_table_start + sb.inode_table_blocks ||
        sb.data_start >= sb.total_blocks ||
        sb.total_blocks * CFS_SECTORS_PER_BLOCK > dev->total_blocks ||
        sb.root_inode >= sb.total_inodes)
    {
        klog_error("cfs", "Corrupt CFS geometry on '%s'", dev->name);
        return false;
    }

    cfs_fs_state_t *st = (cfs_fs_state_t *)kcalloc(1, sizeof(cfs_fs_state_t));
    if (st == NULL)
    {
        klog_error("cfs", "Mount failed: cannot allocate CFS state");
        return false;
    }
    st->dev = dev;
    st->sb = sb;
    st->bitmap_bytes = sb.bitmap_blocks * CFS_BLOCK_SIZE;
    st->bitmap = (uint8_t *)kmalloc(st->bitmap_bytes);
    if (st->bitmap == NULL)
    {
        klog_error("cfs", "Mount failed: cannot allocate %u-byte bitmap", st->bitmap_bytes);
        kfree(st);
        return false;
    }

    for (uint32_t i = 0; i < sb.bitmap_blocks; i++)
    {
        if (!cfs_read_block(st, sb.bitmap_start + i, st->bitmap + i * CFS_BLOCK_SIZE))
        {
            klog_error("cfs", "Mount failed: cannot read bitmap block %u", sb.bitmap_start + i);
            kfree(st->bitmap);
            kfree(st);
            return false;
        }
    }

    cfs_disk_inode_t root_di;
    if (!cfs_read_inode(st, sb.root_inode, &root_di) || root_di.type != CFS_TYPE_DIR)
    {
        klog_error("cfs", "Root inode %u invalid on '%s'", sb.root_inode, dev->name);
        kfree(st->bitmap);
        kfree(st);
        return false;
    }

    *root_out = cfs_make_vfs_node(st, "/", sb.root_inode, &root_di);
    if (*root_out == NULL)
    {
        klog_error("cfs", "Mount failed: cannot create VFS root node");
        kfree(st->bitmap);
        kfree(st);
        return false;
    }

    klog_ok("cfs", "Mounted CFS v%u on '%s' (%u/%u blocks free, %u/%u inodes free)", sb.version,
            dev->name, sb.free_blocks, sb.total_blocks, sb.free_inodes, sb.total_inodes);
    return true;
}

static const vfs_fs_t cfs_fs = {
    .name = "cfs",
    .mount = cfs_mount,
    .unmount = NULL,
};

void cfs_register(void)
{
    vfs_register_fs(&cfs_fs);
}

bool cfs_fsck(const char *dev_name)
{
    blkdev_t *dev = blkdev_find(dev_name);
    if (dev == NULL)
    {
        klog_error("cfs", "fsck: block device '%s' not found", dev_name);
        return false;
    }
    if (dev->block_size != CFS_SECTOR_SIZE)
    {
        klog_error("cfs", "fsck: '%s' has block size %u (expected %u)", dev_name, dev->block_size,
                   CFS_SECTOR_SIZE);
        return false;
    }
    uint8_t sec[CFS_SECTOR_SIZE];
    if (!blkdev_read(dev, 0, 1, sec))
    {
        return false;
    }
    cfs_superblock_t sb;
    memcpy(&sb, sec, sizeof(sb));
    if (sb.magic != CFS_MAGIC || sb.version != CFS_VERSION)
    {
        klog_error("cfs", "fsck: invalid magic/version on '%s'", dev_name);
        return false;
    }
    if (sb.checksum != cfs_compute_sb_checksum(&sb))
    {
        klog_error("cfs", "fsck: superblock checksum mismatch on '%s'", dev_name);
        return false;
    }
    if (sb.block_size != CFS_BLOCK_SIZE || sb.bitmap_start < 1U ||
        sb.inode_table_start < sb.bitmap_start + sb.bitmap_blocks ||
        sb.data_start < sb.inode_table_start + sb.inode_table_blocks ||
        sb.data_start >= sb.total_blocks ||
        sb.total_blocks * CFS_SECTORS_PER_BLOCK > dev->total_blocks ||
        sb.root_inode >= sb.total_inodes)
    {
        klog_error("cfs", "fsck: corrupt CFS geometry on '%s'", dev_name);
        return false;
    }
    if (sb.free_blocks > sb.total_blocks || sb.free_inodes > sb.total_inodes)
    {
        klog_error("cfs", "fsck: inconsistent free counts on '%s'", dev_name);
        return false;
    }
    klog_ok("cfs", "fsck: '%s' clean (%u/%u blocks free, %u/%u inodes free)", dev_name,
            sb.free_blocks, sb.total_blocks, sb.free_inodes, sb.total_inodes);
    return true;
}
