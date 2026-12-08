#include "drivers/blkdev.h"
#include "kernel/log.h"
#include "lib/string.h"

static blkdev_t *blkdevs[BLKDEV_MAX_DEVICES];
static uint32_t blkdev_num = 0;

bool blkdev_register(blkdev_t *dev)
{
    if (dev == NULL || blkdev_num >= BLKDEV_MAX_DEVICES)
    {
        return false;
    }
    blkdevs[blkdev_num++] = dev;
    klog_ok("blkdev", "Registered '%s' (%u blocks x %u B = %u KiB)", dev->name, dev->total_blocks,
            dev->block_size, (dev->total_blocks / 2U));
    return true;
}

blkdev_t *blkdev_find(const char *name)
{
    if (name == NULL)
    {
        return NULL;
    }
    for (uint32_t i = 0; i < blkdev_num; i++)
    {
        if (strcmp(blkdevs[i]->name, name) == 0)
        {
            return blkdevs[i];
        }
    }
    return NULL;
}

blkdev_t *blkdev_get(uint32_t index)
{
    if (index >= blkdev_num)
    {
        return NULL;
    }
    return blkdevs[index];
}

uint32_t blkdev_count(void)
{
    return blkdev_num;
}

bool blkdev_read(blkdev_t *dev, uint32_t lba, uint32_t count, void *buf)
{
    if (dev == NULL || dev->read_blocks == NULL || buf == NULL || count == 0U)
    {
        return false;
    }
    if (lba + count > dev->total_blocks)
    {
        return false;
    }
    return dev->read_blocks(dev, lba, count, buf);
}

bool blkdev_write(blkdev_t *dev, uint32_t lba, uint32_t count, const void *buf)
{
    if (dev == NULL || dev->write_blocks == NULL || buf == NULL || count == 0U)
    {
        return false;
    }
    if (lba + count > dev->total_blocks)
    {
        return false;
    }
    return dev->write_blocks(dev, lba, count, buf);
}

uint32_t blkdev_get_block_size(const blkdev_t *dev)
{
    return (dev != NULL) ? dev->block_size : 0U;
}

uint32_t blkdev_get_total_blocks(const blkdev_t *dev)
{
    return (dev != NULL) ? dev->total_blocks : 0U;
}
