#include "drivers/keyboard.h"
#include "fs/vfs.h"
#include "syscall_internal.h"

int32_t sys_read(uint32_t fd, uint32_t buf_addr, uint32_t count, uint32_t a4, uint32_t a5)
{
    (void)a4;
    (void)a5;
    if (!syscall_validate_ptr(buf_addr, count))
    {
        return -1;
    }
    char *buf = (char *)buf_addr;
    if (fd == 0U)
    {
        uint32_t read_cnt = 0U;
        while (read_cnt < count && keyboard_has_char())
        {
            buf[read_cnt++] = keyboard_getchar();
        }
        return (int32_t)read_cnt;
    }
    return vfs_read((int)fd, buf, count);
}
