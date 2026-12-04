#ifndef KERNEL_ROOTFS_H
#define KERNEL_ROOTFS_H

#include <stdbool.h>

bool rootfs_init_hierarchy(void);
bool rootfs_verify_hierarchy(void);
void rootfs_append_log(const char *path, const char *line);

#endif /* KERNEL_ROOTFS_H */
