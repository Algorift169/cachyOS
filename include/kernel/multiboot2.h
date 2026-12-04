#ifndef KERNEL_MULTIBOOT2_H
#define KERNEL_MULTIBOOT2_H

#include <stdint.h>

#define MULTIBOOT2_BOOTLOADER_MAGIC 0x36D76289U

#define MB2_TAG_END         0U
#define MB2_TAG_CMDLINE     1U
#define MB2_TAG_BOOTLOADER  2U
#define MB2_TAG_MODULE      3U
#define MB2_TAG_BASIC_MEM   4U
#define MB2_TAG_BOOTDEV     5U
#define MB2_TAG_MMAP        6U

#define MB2_MMAP_AVAILABLE        1U
#define MB2_MMAP_RESERVED         2U
#define MB2_MMAP_ACPI_RECLAIMABLE 3U
#define MB2_MMAP_NVS              4U
#define MB2_MMAP_BADRAM           5U

typedef struct __attribute__((packed)) {
    uint32_t total_size;
    uint32_t reserved;
} mb2_info_t;

typedef struct __attribute__((packed)) {
    uint32_t type;
    uint32_t size;
} mb2_tag_t;

typedef struct __attribute__((packed)) {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
} mb2_tag_mmap_t;

typedef struct __attribute__((packed)) {
    uint64_t addr;
    uint64_t len;
    uint32_t type;
    uint32_t reserved;
} mb2_mmap_entry_t;

#endif /* KERNEL_MULTIBOOT2_H */
