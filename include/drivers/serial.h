#ifndef DRIVERS_SERIAL_H
#define DRIVERS_SERIAL_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SERIAL_COM1_PORT 0x3F8

bool serial_init(void);
void serial_putchar(char c);
void serial_write(const char *str);
void serial_write_len(const char *str, size_t len);
void serial_vprintf(const char *fmt, va_list ap);
void serial_printf(const char *fmt, ...);

#endif /* DRIVERS_SERIAL_H */
