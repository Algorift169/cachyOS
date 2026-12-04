# Block Device & ATA PIO Storage

## Block Device Abstraction (`drivers/storage/blkdev.c`)

All filesystems communicate with storage hardware exclusively through `blkdev_t`:
- `blkdev_read(dev, lba, count, buf)`
- `blkdev_write(dev, lba, count, buf)`
- `blkdev_get_block_size(dev)`
- `blkdev_get_total_blocks(dev)`

## ATA PIO Driver (`drivers/storage/ata_pio.c`)

- Probes Primary ATA bus (`0x1F0`–`0x1F7`, control `0x3F6`) for Master (`hda`) and Slave (`hdb`) using `ATA_CMD_IDENTIFY` (`0xEC`).
- Uses 28-bit LBA PIO mode (`0x20` read, `0x30` write) with 400 ns status delays, `BSY`/`DRQ` polling, and `CACHE FLUSH` (`0xE7`) after sector writes.
- Limitations: Polling PIO is synchronous and slower than DMA; 28-bit LBA limits addressable disk size to 128 GiB.
