#include "drivers/ata.h"
#include "arch/x86/io.h"
#include "drivers/blkdev.h"
#include "kernel/log.h"
#include "lib/string.h"
#include <stdbool.h>
#include <stdint.h>

#define ATA_PRIMARY_IO   0x1F0U
#define ATA_PRIMARY_CTRL 0x3F6U

#define ATA_REG_DATA     0x00U
#define ATA_REG_ERROR    0x01U
#define ATA_REG_SECCOUNT 0x02U
#define ATA_REG_LBA0     0x03U
#define ATA_REG_LBA1     0x04U
#define ATA_REG_LBA2     0x05U
#define ATA_REG_HDDEVSEL 0x06U
#define ATA_REG_COMMAND  0x07U
#define ATA_REG_STATUS   0x07U

#define ATA_CMD_READ_PIO    0x20U
#define ATA_CMD_WRITE_PIO   0x30U
#define ATA_CMD_CACHE_FLUSH 0xE7U
#define ATA_CMD_IDENTIFY    0xECU

#define ATA_SR_BSY 0x80U
#define ATA_SR_DRQ 0x08U
#define ATA_SR_ERR 0x01U

#define ATA_SECTOR_SIZE 512U

typedef struct {
    uint16_t io_base;
    uint16_t ctrl_base;
    uint8_t drive_num; /* 0 = master, 1 = slave */
} ata_drive_t;

static ata_drive_t ata_drives[2];
static blkdev_t ata_blkdevs[2];

static void ata_400ns_delay(uint16_t ctrl_base) {
    (void)inb(ctrl_base);
    (void)inb(ctrl_base);
    (void)inb(ctrl_base);
    (void)inb(ctrl_base);
}

static bool ata_wait_not_busy(uint16_t io_base) {
    for (uint32_t i = 0; i < 1000000U; i++) {
        uint8_t status = inb(io_base + ATA_REG_STATUS);
        if ((status & ATA_SR_BSY) == 0U) {
            return true;
        }
    }
    return false;
}

static bool ata_wait_drq(uint16_t io_base) {
    for (uint32_t i = 0; i < 1000000U; i++) {
        uint8_t status = inb(io_base + ATA_REG_STATUS);
        if (status & ATA_SR_ERR) {
            return false;
        }
        if ((status & ATA_SR_BSY) == 0U && (status & ATA_SR_DRQ) != 0U) {
            return true;
        }
    }
    return false;
}

static bool ata_read_sectors(blkdev_t *dev, uint32_t lba, uint32_t count,
                             void *buf) {
    ata_drive_t *drv = (ata_drive_t *)dev->priv;
    uint16_t *out = (uint16_t *)buf;

    for (uint32_t s = 0; s < count; s++) {
        uint32_t cur_lba = lba + s;
        if (!ata_wait_not_busy(drv->io_base)) {
            return false;
        }
        outb(drv->io_base + ATA_REG_HDDEVSEL,
             (uint8_t)(0xE0U | (drv->drive_num << 4U) |
                       ((cur_lba >> 24U) & 0x0FU)));
        ata_400ns_delay(drv->ctrl_base);

        outb(drv->io_base + ATA_REG_SECCOUNT, 1U);
        outb(drv->io_base + ATA_REG_LBA0, (uint8_t)(cur_lba & 0xFFU));
        outb(drv->io_base + ATA_REG_LBA1, (uint8_t)((cur_lba >> 8U) & 0xFFU));
        outb(drv->io_base + ATA_REG_LBA2, (uint8_t)((cur_lba >> 16U) & 0xFFU));
        outb(drv->io_base + ATA_REG_COMMAND, ATA_CMD_READ_PIO);

        if (!ata_wait_drq(drv->io_base)) {
            return false;
        }

        uint16_t *dst = out + s * (ATA_SECTOR_SIZE / 2U);
        for (uint32_t w = 0; w < ATA_SECTOR_SIZE / 2U; w++) {
            dst[w] = inw(drv->io_base + ATA_REG_DATA);
        }
    }
    return true;
}

static bool ata_write_sectors(blkdev_t *dev, uint32_t lba, uint32_t count,
                              const void *buf) {
    ata_drive_t *drv = (ata_drive_t *)dev->priv;
    const uint16_t *in = (const uint16_t *)buf;

    for (uint32_t s = 0; s < count; s++) {
        uint32_t cur_lba = lba + s;
        if (!ata_wait_not_busy(drv->io_base)) {
            return false;
        }
        outb(drv->io_base + ATA_REG_HDDEVSEL,
             (uint8_t)(0xE0U | (drv->drive_num << 4U) |
                       ((cur_lba >> 24U) & 0x0FU)));
        ata_400ns_delay(drv->ctrl_base);

        outb(drv->io_base + ATA_REG_SECCOUNT, 1U);
        outb(drv->io_base + ATA_REG_LBA0, (uint8_t)(cur_lba & 0xFFU));
        outb(drv->io_base + ATA_REG_LBA1, (uint8_t)((cur_lba >> 8U) & 0xFFU));
        outb(drv->io_base + ATA_REG_LBA2, (uint8_t)((cur_lba >> 16U) & 0xFFU));
        outb(drv->io_base + ATA_REG_COMMAND, ATA_CMD_WRITE_PIO);

        if (!ata_wait_drq(drv->io_base)) {
            return false;
        }

        const uint16_t *src = in + s * (ATA_SECTOR_SIZE / 2U);
        for (uint32_t w = 0; w < ATA_SECTOR_SIZE / 2U; w++) {
            outw(drv->io_base + ATA_REG_DATA, src[w]);
        }

        outb(drv->io_base + ATA_REG_COMMAND, ATA_CMD_CACHE_FLUSH);
        (void)ata_wait_not_busy(drv->io_base);
    }
    return true;
}

static void ata_probe_drive(uint8_t drive_num, const char *name) {
    uint16_t io = ATA_PRIMARY_IO;
    uint16_t ctrl = ATA_PRIMARY_CTRL;

    outb(io + ATA_REG_HDDEVSEL, (uint8_t)(0xA0U | (drive_num << 4U)));
    ata_400ns_delay(ctrl);

    outb(io + ATA_REG_SECCOUNT, 0);
    outb(io + ATA_REG_LBA0, 0);
    outb(io + ATA_REG_LBA1, 0);
    outb(io + ATA_REG_LBA2, 0);
    outb(io + ATA_REG_COMMAND, ATA_CMD_IDENTIFY);

    uint8_t status = inb(io + ATA_REG_STATUS);
    if (status == 0U || status == 0xFFU) {
        return; /* No drive */
    }

    if (!ata_wait_not_busy(io)) {
        return;
    }
    /* Check if ATAPI/SATA rather than PATA */
    if (inb(io + ATA_REG_LBA1) != 0U || inb(io + ATA_REG_LBA2) != 0U) {
        return;
    }
    if (!ata_wait_drq(io)) {
        return;
    }

    uint16_t ident[256];
    for (int i = 0; i < 256; i++) {
        ident[i] = inw(io + ATA_REG_DATA);
    }

    uint32_t sectors = (uint32_t)ident[60] | ((uint32_t)ident[61] << 16U);
    if (sectors == 0U) {
        return;
    }

    ata_drives[drive_num].io_base = io;
    ata_drives[drive_num].ctrl_base = ctrl;
    ata_drives[drive_num].drive_num = drive_num;

    blkdev_t *bdev = &ata_blkdevs[drive_num];
    memset(bdev, 0, sizeof(blkdev_t));
    strcpy(bdev->name, name);
    bdev->block_size = ATA_SECTOR_SIZE;
    bdev->total_blocks = sectors;
    bdev->priv = &ata_drives[drive_num];
    bdev->read_blocks = ata_read_sectors;
    bdev->write_blocks = ata_write_sectors;

    blkdev_register(bdev);
}

void ata_init(void) {
    /* Disable ATA IRQ on primary control port (we use polling PIO) */
    outb(ATA_PRIMARY_CTRL, 0x02U);
    ata_probe_drive(0, "hda");
    ata_probe_drive(1, "hdb");
    klog_ok("ata", "ATA PIO probe complete (%u block device(s))",
            blkdev_count());
}
