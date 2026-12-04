#include "fs/cfs.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool write_block(FILE *fp, uint32_t block_idx, const void *buf) {
    if (fseek(fp, (long)block_idx * CFS_BLOCK_SIZE, SEEK_SET) != 0) {
        return false;
    }
    return fwrite(buf, CFS_BLOCK_SIZE, 1, fp) == 1;
}

static bool read_block(FILE *fp, uint32_t block_idx, void *buf) {
    if (fseek(fp, (long)block_idx * CFS_BLOCK_SIZE, SEEK_SET) != 0) {
        return false;
    }
    return fread(buf, CFS_BLOCK_SIZE, 1, fp) == 1;
}

static int cmd_format(const char *path, uint32_t size_mb) {
    if (size_mb < 1U || size_mb > 512U) {
        fprintf(stderr, "Error: size_mb must be between 1 and 512\n");
        return 1;
    }

    uint32_t total_blocks = (size_mb * 1024U * 1024U) / CFS_BLOCK_SIZE;
    uint32_t bitmap_blocks = (total_blocks + (CFS_BLOCK_SIZE * 8U - 1U)) /
                             (CFS_BLOCK_SIZE * 8U);
    uint32_t total_inodes = 256U;
    uint32_t inode_table_blocks =
        (total_inodes + CFS_INODES_PER_BLOCK - 1U) / CFS_INODES_PER_BLOCK;
    uint32_t data_start = 1U + bitmap_blocks + inode_table_blocks;

    if (data_start >= total_blocks) {
        fprintf(stderr, "Error: image too small for CFS metadata\n");
        return 1;
    }

    FILE *fp = fopen(path, "wb+");
    if (!fp) {
        perror("fopen");
        return 1;
    }

    uint8_t zero[CFS_BLOCK_SIZE];
    memset(zero, 0, sizeof(zero));
    for (uint32_t b = 0; b < total_blocks; b++) {
        if (!write_block(fp, b, zero)) {
            fprintf(stderr, "Error writing block %u\n", b);
            fclose(fp);
            return 1;
        }
    }

    cfs_superblock_t sb;
    memset(&sb, 0, sizeof(sb));
    sb.magic = CFS_MAGIC;
    sb.version = CFS_VERSION;
    sb.block_size = CFS_BLOCK_SIZE;
    sb.total_blocks = total_blocks;
    sb.free_blocks = total_blocks - data_start;
    sb.total_inodes = total_inodes;
    sb.free_inodes = total_inodes - 1U; /* inode 0 is root */
    sb.bitmap_start = 1U;
    sb.bitmap_blocks = bitmap_blocks;
    sb.inode_table_start = 1U + bitmap_blocks;
    sb.inode_table_blocks = inode_table_blocks;
    sb.data_start = data_start;
    sb.root_inode = 0U;
    sb.checksum = cfs_compute_sb_checksum(&sb);

    uint8_t blk0[CFS_BLOCK_SIZE];
    memset(blk0, 0, sizeof(blk0));
    memcpy(blk0, &sb, sizeof(sb));
    if (!write_block(fp, 0, blk0)) {
        fclose(fp);
        return 1;
    }

    /* Mark metadata blocks [0 .. data_start) as used in bitmap */
    uint8_t *bitmap = calloc(bitmap_blocks, CFS_BLOCK_SIZE);
    if (!bitmap) {
        fclose(fp);
        return 1;
    }
    for (uint32_t b = 0; b < data_start; b++) {
        bitmap[b >> 3U] |= (uint8_t)(1U << (b & 7U));
    }
    for (uint32_t i = 0; i < bitmap_blocks; i++) {
        if (!write_block(fp, sb.bitmap_start + i, bitmap + i * CFS_BLOCK_SIZE)) {
            free(bitmap);
            fclose(fp);
            return 1;
        }
    }
    free(bitmap);

    /* Initialize root inode (inode 0) as empty directory */
    cfs_disk_inode_t root;
    memset(&root, 0, sizeof(root));
    root.type = CFS_TYPE_DIR;
    root.mode = 0755U;

    uint8_t iblk[CFS_BLOCK_SIZE];
    memset(iblk, 0, sizeof(iblk));
    memcpy(iblk, &root, sizeof(root));
    if (!write_block(fp, sb.inode_table_start, iblk)) {
        fclose(fp);
        return 1;
    }

    fclose(fp);
    printf("Formatted '%s' as CFS v%u (%u MiB, %u blocks, data_start=%u)\n",
           path, sb.version, size_mb, total_blocks, data_start);
    return 0;
}

static int cmd_add(const char *img_path, const char *src_path,
                   const char *name) {
    if (strlen(name) == 0 || strlen(name) >= CFS_MAX_NAME) {
        fprintf(stderr, "Error: invalid CFS filename '%s'\n", name);
        return 1;
    }

    FILE *fp = fopen(img_path, "rb+");
    if (!fp) {
        perror("fopen image");
        return 1;
    }
    FILE *src = fopen(src_path, "rb");
    if (!src) {
        perror("fopen source");
        fclose(fp);
        return 1;
    }

    fseek(src, 0, SEEK_END);
    long fsize = ftell(src);
    fseek(src, 0, SEEK_SET);
    if (fsize < 0 || (uint64_t)fsize > (uint64_t)CFS_DIRECT_BLOCKS * CFS_BLOCK_SIZE) {
        fprintf(stderr, "Error: source file too large for direct-block CFS\n");
        fclose(src);
        fclose(fp);
        return 1;
    }

    uint8_t blk0[CFS_BLOCK_SIZE];
    if (!read_block(fp, 0, blk0)) {
        fclose(src);
        fclose(fp);
        return 1;
    }
    cfs_superblock_t sb;
    memcpy(&sb, blk0, sizeof(sb));
    if (sb.magic != CFS_MAGIC || sb.checksum != cfs_compute_sb_checksum(&sb)) {
        fprintf(stderr, "Error: invalid or corrupt CFS superblock\n");
        fclose(src);
        fclose(fp);
        return 1;
    }

    uint8_t *bitmap = malloc(sb.bitmap_blocks * CFS_BLOCK_SIZE);
    for (uint32_t i = 0; i < sb.bitmap_blocks; i++) {
        if (!read_block(fp, sb.bitmap_start + i, bitmap + i * CFS_BLOCK_SIZE)) {
            free(bitmap);
            fclose(src);
            fclose(fp);
            return 1;
        }
    }

    /* Find free inode */
    uint32_t ino = 0;
    bool found_ino = false;
    uint8_t iblk[CFS_BLOCK_SIZE];
    for (uint32_t i = 1; i < sb.total_inodes; i++) {
        uint32_t b = i / CFS_INODES_PER_BLOCK;
        uint32_t idx = i % CFS_INODES_PER_BLOCK;
        read_block(fp, sb.inode_table_start + b, iblk);
        cfs_disk_inode_t *di = (cfs_disk_inode_t *)(iblk + idx * 64U);
        if (di->type == CFS_TYPE_FREE) {
            ino = i;
            found_ino = true;
            break;
        }
    }
    if (!found_ino) {
        fprintf(stderr, "Error: no free inodes\n");
        free(bitmap);
        fclose(src);
        fclose(fp);
        return 1;
    }

    /* Allocate data blocks and write file */
    cfs_disk_inode_t file_di;
    memset(&file_di, 0, sizeof(file_di));
    file_di.type = CFS_TYPE_FILE;
    file_di.mode = 0644U;
    file_di.size = (uint32_t)fsize;

    uint32_t remaining = (uint32_t)fsize;
    uint32_t blk_slot = 0;
    uint8_t fbuf[CFS_BLOCK_SIZE];

    while (remaining > 0U || blk_slot == 0U) {
        uint32_t alloc_b = 0;
        for (uint32_t b = sb.data_start; b < sb.total_blocks; b++) {
            if ((bitmap[b >> 3U] & (1U << (b & 7U))) == 0U) {
                bitmap[b >> 3U] |= (uint8_t)(1U << (b & 7U));
                sb.free_blocks--;
                alloc_b = b;
                break;
            }
        }
        if (alloc_b == 0U) {
            fprintf(stderr, "Error: disk full\n");
            free(bitmap);
            fclose(src);
            fclose(fp);
            return 1;
        }
        memset(fbuf, 0, sizeof(fbuf));
        if (remaining > 0U) {
            size_t chunk = (remaining > CFS_BLOCK_SIZE) ? CFS_BLOCK_SIZE : remaining;
            if (fread(fbuf, 1, chunk, src) != chunk) {
                free(bitmap);
                fclose(src);
                fclose(fp);
                return 1;
            }
            remaining -= (uint32_t)chunk;
        }
        write_block(fp, alloc_b, fbuf);
        file_di.direct[blk_slot++] = alloc_b;
        file_di.blocks_used++;
        if (remaining == 0U) {
            break;
        }
    }

    /* Write file inode */
    {
        uint32_t b = ino / CFS_INODES_PER_BLOCK;
        uint32_t idx = ino % CFS_INODES_PER_BLOCK;
        read_block(fp, sb.inode_table_start + b, iblk);
        memcpy(iblk + idx * 64U, &file_di, sizeof(file_di));
        write_block(fp, sb.inode_table_start + b, iblk);
        sb.free_inodes--;
    }

    /* Read root inode and add directory entry */
    read_block(fp, sb.inode_table_start, iblk);
    cfs_disk_inode_t root_di;
    memcpy(&root_di, iblk, sizeof(root_di));

    if (root_di.direct[0] == 0U) {
        for (uint32_t b = sb.data_start; b < sb.total_blocks; b++) {
            if ((bitmap[b >> 3U] & (1U << (b & 7U))) == 0U) {
                bitmap[b >> 3U] |= (uint8_t)(1U << (b & 7U));
                sb.free_blocks--;
                root_di.direct[0] = b;
                root_di.blocks_used = 1U;
                root_di.size = CFS_BLOCK_SIZE;
                uint8_t zero[CFS_BLOCK_SIZE];
                memset(zero, 0, sizeof(zero));
                write_block(fp, b, zero);
                memcpy(iblk, &root_di, sizeof(root_di));
                write_block(fp, sb.inode_table_start, iblk);
                break;
            }
        }
    }

    uint8_t dblk[CFS_BLOCK_SIZE];
    read_block(fp, root_di.direct[0], dblk);
    cfs_disk_dirent_t *entries = (cfs_disk_dirent_t *)dblk;
    for (uint32_t e = 0; e < CFS_DIRENTS_PER_BLOCK; e++) {
        if (entries[e].type == CFS_TYPE_FREE) {
            memset(&entries[e], 0, sizeof(cfs_disk_dirent_t));
            entries[e].inode = ino;
            entries[e].type = CFS_TYPE_FILE;
            entries[e].name_len = (uint16_t)strlen(name);
            strncpy(entries[e].name, name, CFS_MAX_NAME - 1);
            write_block(fp, root_di.direct[0], dblk);
            break;
        }
    }

    for (uint32_t i = 0; i < sb.bitmap_blocks; i++) {
        write_block(fp, sb.bitmap_start + i, bitmap + i * CFS_BLOCK_SIZE);
    }
    sb.checksum = cfs_compute_sb_checksum(&sb);
    memset(blk0, 0, sizeof(blk0));
    memcpy(blk0, &sb, sizeof(sb));
    write_block(fp, 0, blk0);

    free(bitmap);
    fclose(src);
    fclose(fp);
    printf("Added '%s' (%ld bytes, inode %u) to '%s'\n", name, fsize, ino,
           img_path);
    return 0;
}

static int cmd_info(const char *img_path) {
    FILE *fp = fopen(img_path, "rb");
    if (!fp) {
        perror("fopen");
        return 1;
    }

    uint8_t blk0[CFS_BLOCK_SIZE];
    if (!read_block(fp, 0, blk0)) {
        fclose(fp);
        return 1;
    }
    cfs_superblock_t sb;
    memcpy(&sb, blk0, sizeof(sb));

    if (sb.magic != CFS_MAGIC) {
        fprintf(stderr, "Invalid CFS magic: 0x%08x\n", sb.magic);
        fclose(fp);
        return 1;
    }
    uint32_t calc = cfs_compute_sb_checksum(&sb);
    printf("CFS Image: %s\n", img_path);
    printf("  Magic      : 0x%08x (valid)\n", sb.magic);
    printf("  Version    : %u\n", sb.version);
    printf("  Block Size : %u bytes\n", sb.block_size);
    printf("  Blocks     : %u total, %u free (data_start=%u)\n",
           sb.total_blocks, sb.free_blocks, sb.data_start);
    printf("  Inodes     : %u total, %u free\n", sb.total_inodes,
           sb.free_inodes);
    printf("  Checksum   : 0x%08x (%s)\n", sb.checksum,
           (sb.checksum == calc) ? "OK" : "CORRUPT");

    uint8_t iblk[CFS_BLOCK_SIZE];
    read_block(fp, sb.inode_table_start, iblk);
    cfs_disk_inode_t root_di;
    memcpy(&root_di, iblk, sizeof(root_di));

    printf("  Root entries:\n");
    for (uint32_t b = 0; b < CFS_DIRECT_BLOCKS; b++) {
        if (root_di.direct[b] == 0U) {
            continue;
        }
        uint8_t dblk[CFS_BLOCK_SIZE];
        read_block(fp, root_di.direct[b], dblk);
        cfs_disk_dirent_t *entries = (cfs_disk_dirent_t *)dblk;
        for (uint32_t e = 0; e < CFS_DIRENTS_PER_BLOCK; e++) {
            if (entries[e].type != CFS_TYPE_FREE) {
                printf("    [%u] %s (type=%u)\n", entries[e].inode,
                       entries[e].name, entries[e].type);
            }
        }
    }

    fclose(fp);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 4 && strcmp(argv[1], "format") == 0) {
        return cmd_format(argv[2], (uint32_t)atoi(argv[3]));
    }
    if (argc >= 5 && strcmp(argv[1], "add") == 0) {
        return cmd_add(argv[2], argv[3], argv[4]);
    }
    if (argc >= 3 && strcmp(argv[1], "info") == 0) {
        return cmd_info(argv[2]);
    }
    fprintf(stderr, "Usage:\n"
                    "  %s format <image> <size_mb>\n"
                    "  %s add <image> <host_file> <cfs_name>\n"
                    "  %s info <image>\n",
            argv[0], argv[0], argv[0]);
    return 1;
}
