#include "drivers/serial.h"
#include "drivers/vga.h"
#include "fs/vfs.h"
#include "syscall_internal.h"

int32_t sys_write(uint32_t fd, uint32_t buf_addr, uint32_t count, uint32_t a4, uint32_t a5)
{
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(buf_addr, count))
    {
        return -1;
    }
    const char *buf = (const char *)buf_addr;
    if (fd == 1U || fd == 2U)
    {
        vga_write_len(buf, count);
        serial_write_len(buf, count);
        return (int32_t)count;
    }
    return vfs_write((int)fd, buf, count);
}
