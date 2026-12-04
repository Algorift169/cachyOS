#ifndef DRIVERS_BLKDEV_H
#define DRIVERS_BLKDEV_H

#include <stdbool.h>
#include <stdint.h>

#define BLKDEV_MAX_DEVICES 8

typedef struct blkdev blkdev_t;

struct blkdev {
    char name[16];
    uint32_t block_size;
    uint32_t total_blocks;
    void *priv;
    bool (*read_blocks)(blkdev_t *dev, uint32_t lba, uint32_t count, void *buf);
    bool (*write_blocks)(blkdev_t *dev, uint32_t lba, uint32_t count,
                         const void *buf);
};

bool blkdev_register(blkdev_t *dev);
blkdev_t *blkdev_find(const char *name);
blkdev_t *blkdev_get(uint32_t index);
uint32_t blkdev_count(void);

bool blkdev_read(blkdev_t *dev, uint32_t lba, uint32_t count, void *buf);
bool blkdev_write(blkdev_t *dev, uint32_t lba, uint32_t count, const void *buf);
uint32_t blkdev_get_block_size(const blkdev_t *dev);
uint32_t blkdev_get_total_blocks(const blkdev_t *dev);

#endif /* DRIVERS_BLKDEV_H */
