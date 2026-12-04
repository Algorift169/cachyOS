#ifndef FS_CFS_H
#define FS_CFS_H

#include <stdint.h>

#define CFS_MAGIC             0x43465331U /* "CFS1" */
#define CFS_VERSION           1U
#define CFS_BLOCK_SIZE        4096U
#define CFS_SECTOR_SIZE       512U
#define CFS_SECTORS_PER_BLOCK (CFS_BLOCK_SIZE / CFS_SECTOR_SIZE)
#define CFS_DIRECT_BLOCKS     10U
#define CFS_MAX_NAME          56U

#define CFS_TYPE_FREE 0U
#define CFS_TYPE_FILE 1U
#define CFS_TYPE_DIR  2U

#define CFS_INODES_PER_BLOCK  (CFS_BLOCK_SIZE / 64U)
#define CFS_DIRENTS_PER_BLOCK (CFS_BLOCK_SIZE / 64U)

/* 64-byte on-disk superblock (stored at offset 0 of block 0) */
typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t version;
    uint32_t block_size;
    uint32_t total_blocks;
    uint32_t free_blocks;
    uint32_t total_inodes;
    uint32_t free_inodes;
    uint32_t bitmap_start;
    uint32_t bitmap_blocks;
    uint32_t inode_table_start;
    uint32_t inode_table_blocks;
    uint32_t data_start;
    uint32_t root_inode;
    uint32_t reserved[2];
    uint32_t checksum;
} cfs_superblock_t;

/* 64-byte on-disk inode */
typedef struct __attribute__((packed)) {
    uint16_t type;
    uint16_t mode;
    uint32_t size;
    uint32_t blocks_used;
    uint32_t ctime;
    uint32_t mtime;
    uint32_t direct[CFS_DIRECT_BLOCKS];
    uint16_t uid;
    uint16_t gid;
} cfs_disk_inode_t;

/* 64-byte on-disk directory entry */
typedef struct __attribute__((packed)) {
    uint32_t inode;
    uint16_t type;
    uint16_t name_len;
    char name[CFS_MAX_NAME];
} cfs_disk_dirent_t;

static inline uint32_t cfs_compute_sb_checksum(const cfs_superblock_t *sb) {
    const uint8_t *bytes = (const uint8_t *)sb;
    uint32_t hash = 2166136261U;
    /* Hash all fields before checksum (first 60 bytes) */
    for (uint32_t i = 0; i < 60U; i++) {
        hash ^= bytes[i];
        hash *= 16777619U;
    }
    return hash;
}

#ifdef __CACHYOS_KERNEL__
#include <stdbool.h>
void cfs_register(void);
bool cfs_fsck(const char *dev_name);
#endif

#endif /* FS_CFS_H */
