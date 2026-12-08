#include "drivers/serial.h"
#include "arch/x86/io.h"
#include "lib/format.h"

static bool serial_ready = false;

static bool serial_is_transmit_empty(void)
{
    return (inb(SERIAL_COM1_PORT + 5) & 0x20) != 0;
}

bool serial_init(void)
{
    outb(SERIAL_COM1_PORT + 1, 0x00); /* Disable all interrupts */
    outb(SERIAL_COM1_PORT + 3, 0x80); /* Enable DLAB (set baud rate divisor) */
    outb(SERIAL_COM1_PORT + 0, 0x03); /* Set divisor to 3 (38400 baud) low */
    outb(SERIAL_COM1_PORT + 1, 0x00); /* high byte */
    outb(SERIAL_COM1_PORT + 3, 0x03); /* 8 bits, no parity, one stop bit */
    outb(SERIAL_COM1_PORT + 2, 0xC7); /* Enable FIFO, clear, 14-byte threshold */
    outb(SERIAL_COM1_PORT + 4, 0x0B); /* IRQs enabled, RTS/DSR set */

    /* Loopback test to verify serial chip is present */
    outb(SERIAL_COM1_PORT + 4, 0x1E); /* Set in loopback mode */
    outb(SERIAL_COM1_PORT + 0, 0xAE); /* Test byte */

    if (inb(SERIAL_COM1_PORT + 0) != 0xAE)
    {
        serial_ready = false;
        return false;
    }

    /* Normal operation mode */
    outb(SERIAL_COM1_PORT + 4, 0x0F);
    serial_ready = true;
    return true;
}

void serial_putchar(char c)
{
    if (!serial_ready)
    {
        return;
    }
    if (c == '\n')
    {
        while (!serial_is_transmit_empty())
        {
        }
        outb(SERIAL_COM1_PORT, '\r');
    }
    while (!serial_is_transmit_empty())
    {
    }
    outb(SERIAL_COM1_PORT, (uint8_t)c);
}

void serial_write(const char *str)
{
    if (!serial_ready || str == NULL)
    {
        return;
    }
    while (*str != '\0')
    {
        serial_putchar(*str++);
    }
}

void serial_write_len(const char *str, size_t len)
{
    if (!serial_ready || str == NULL)
    {
        return;
    }
    for (size_t i = 0; i < len; i++)
    {
        serial_putchar(str[i]);
    }
}

void serial_vprintf(const char *fmt, va_list ap)
{
    if (!serial_ready)
    {
        return;
    }
    char buf[512];
    vsnprintf(buf, sizeof(buf), fmt, ap);
    serial_write(buf);
}

void serial_printf(const char *fmt, ...)
{
    if (!serial_ready)
    {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    serial_vprintf(fmt, ap);
    va_end(ap);
}
