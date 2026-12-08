#include "lib/format.h"
#include <stdbool.h>
#include <stdint.h>

static void emit_char(char *buf, size_t size, size_t *pos, char c)
{
    if (*pos + 1 < size && buf != NULL)
    {
        buf[*pos] = c;
    }
    (*pos)++;
}

static uint64_t udivmod64_small(uint64_t n, uint32_t base, uint32_t *rem_out)
{
    uint64_t q = 0;
    uint32_t rem = 0;
    for (int i = 63; i >= 0; i--)
    {
        rem = (rem << 1) | (uint32_t)((n >> i) & 1ULL);
        if (rem >= base)
        {
            rem -= base;
            q |= (1ULL << i);
        }
    }
    if (rem_out != NULL)
    {
        *rem_out = rem;
    }
    return q;
}

static void format_uint64(char *buf, size_t size, size_t *pos, uint64_t val, uint32_t base,
                          bool upper, int width, char pad, bool neg, bool left_align)
{
    char tmp[32];
    int idx = 0;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";

    if (val == 0)
    {
        tmp[idx++] = '0';
    }
    else
    {
        while (val > 0)
        {
            uint32_t rem = 0;
            val = udivmod64_small(val, base, &rem);
            tmp[idx++] = digits[rem];
        }
    }

    int total_len = idx + (neg ? 1 : 0);
    if (!left_align)
    {
        if (neg && pad == '0')
        {
            emit_char(buf, size, pos, '-');
        }
        for (int i = total_len; i < width; i++)
        {
            emit_char(buf, size, pos, pad);
        }
        if (neg && pad != '0')
        {
            emit_char(buf, size, pos, '-');
        }
    }
    else if (neg)
    {
        emit_char(buf, size, pos, '-');
    }

    while (idx > 0)
    {
        emit_char(buf, size, pos, tmp[--idx]);
    }

    if (left_align)
    {
        for (int i = total_len; i < width; i++)
        {
            emit_char(buf, size, pos, ' ');
        }
    }
}

int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    size_t pos = 0;

    while (*fmt != '\0')
    {
        if (*fmt != '%')
        {
            emit_char(buf, size, &pos, *fmt++);
            continue;
        }
        fmt++; /* skip '%' */

        if (*fmt == '%')
        {
            emit_char(buf, size, &pos, '%');
            fmt++;
            continue;
        }

        bool left_align = false;
        char pad = ' ';
        while (*fmt == '-' || *fmt == '0')
        {
            if (*fmt == '-')
            {
                left_align = true;
            }
            else if (*fmt == '0')
            {
                pad = '0';
            }
            fmt++;
        }
        if (left_align)
        {
            pad = ' ';
        }

        int width = 0;
        while (*fmt >= '0' && *fmt <= '9')
        {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }

        bool is_long_long = false;
        if (*fmt == 'l')
        {
            fmt++;
            if (*fmt == 'l')
            {
                is_long_long = true;
                fmt++;
            }
        }
        else if (*fmt == 'z')
        {
            fmt++;
        }

        char spec = *fmt++;
        switch (spec)
        {
        case 'c':
        {
            char c = (char)va_arg(ap, int);
            emit_char(buf, size, &pos, c);
            break;
        }
        case 's':
        {
            const char *s = va_arg(ap, const char *);
            if (s == NULL)
            {
                s = "(null)";
            }
            int len = 0;
            while (s[len] != '\0')
            {
                len++;
            }
            if (!left_align)
            {
                for (int i = len; i < width; i++)
                {
                    emit_char(buf, size, &pos, ' ');
                }
            }
            while (*s != '\0')
            {
                emit_char(buf, size, &pos, *s++);
            }
            if (left_align)
            {
                for (int i = len; i < width; i++)
                {
                    emit_char(buf, size, &pos, ' ');
                }
            }
            break;
        }
        case 'd':
        case 'i':
        {
            int64_t val = is_long_long ? va_arg(ap, int64_t) : (int64_t)va_arg(ap, int32_t);
            bool neg = val < 0;
            uint64_t uval = neg ? (uint64_t)(-val) : (uint64_t)val;
            format_uint64(buf, size, &pos, uval, 10, false, width, pad, neg, left_align);
            break;
        }
        case 'u':
        {
            uint64_t val = is_long_long ? va_arg(ap, uint64_t) : (uint64_t)va_arg(ap, uint32_t);
            format_uint64(buf, size, &pos, val, 10, false, width, pad, false, left_align);
            break;
        }
        case 'x':
        case 'X':
        {
            uint64_t val = is_long_long ? va_arg(ap, uint64_t) : (uint64_t)va_arg(ap, uint32_t);
            format_uint64(buf, size, &pos, val, 16, spec == 'X', width, pad, false, left_align);
            break;
        }
        case 'p':
        {
            uintptr_t ptr = (uintptr_t)va_arg(ap, void *);
            emit_char(buf, size, &pos, '0');
            emit_char(buf, size, &pos, 'x');
            format_uint64(buf, size, &pos, (uint64_t)ptr, 16, false, 8, '0', false, false);
            break;
        }
        default:
            emit_char(buf, size, &pos, '%');
            if (spec != '\0')
            {
                emit_char(buf, size, &pos, spec);
            }
            break;
        }
    }

    if (size > 0 && buf != NULL)
    {
        size_t term = (pos < size) ? pos : (size - 1);
        buf[term] = '\0';
    }
    return (int)pos;
}

int snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int ret = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return ret;
}
