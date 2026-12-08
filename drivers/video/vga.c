#include "drivers/vga.h"
#include "arch/x86/io.h"
#include "lib/format.h"
#include "lib/string.h"

#define VGA_CRTC_INDEX_PORT 0x3D4
#define VGA_CRTC_DATA_PORT 0x3D5

static volatile uint16_t *const vga_buffer = (volatile uint16_t *)VGA_MEMORY;
static uint8_t vga_row = 0;
static uint8_t vga_col = 0;
static uint8_t vga_color = 0x07; /* Light grey on black */

static void vga_enable_hw_cursor(void)
{
    outb(VGA_CRTC_INDEX_PORT, 0x0A);
    outb(VGA_CRTC_DATA_PORT, 0x0E);
    outb(VGA_CRTC_INDEX_PORT, 0x0B);
    outb(VGA_CRTC_DATA_PORT, 0x0F);
}

static uint16_t vga_make_entry(char c, uint8_t color)
{
    return (uint16_t)(uint8_t)c | ((uint16_t)color << 8);
}

static void vga_update_hw_cursor(void)
{
    uint16_t pos = (uint16_t)vga_row * VGA_WIDTH + (uint16_t)vga_col;
    outb(VGA_CRTC_INDEX_PORT, 0x0F);
    outb(VGA_CRTC_DATA_PORT, (uint8_t)(pos & 0xFF));
    outb(VGA_CRTC_INDEX_PORT, 0x0E);
    outb(VGA_CRTC_DATA_PORT, (uint8_t)((pos >> 8) & 0xFF));
}

static void vga_scroll(void)
{
    for (uint8_t r = 1; r < VGA_HEIGHT; r++)
    {
        for (uint8_t c = 0; c < VGA_WIDTH; c++)
        {
            vga_buffer[(r - 1) * VGA_WIDTH + c] = vga_buffer[r * VGA_WIDTH + c];
        }
    }
    uint16_t blank = vga_make_entry(' ', vga_color);
    for (uint8_t c = 0; c < VGA_WIDTH; c++)
    {
        vga_buffer[(VGA_HEIGHT - 1) * VGA_WIDTH + c] = blank;
    }
    vga_row = VGA_HEIGHT - 1;
}

void vga_init(void)
{
    vga_color = vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    vga_enable_hw_cursor();
    vga_clear();
}

void vga_clear(void)
{
    uint16_t blank = vga_make_entry(' ', vga_color);
    for (size_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
    {
        vga_buffer[i] = blank;
    }
    vga_row = 0;
    vga_col = 0;
    vga_update_hw_cursor();
}

void vga_set_color(vga_color_t fg, vga_color_t bg)
{
    vga_color = vga_entry_color(fg, bg);
}

uint8_t vga_get_color(void)
{
    return vga_color;
}

void vga_set_raw_color(uint8_t color)
{
    vga_color = color;
}

void vga_set_cursor(uint8_t row, uint8_t col)
{
    if (row >= VGA_HEIGHT)
    {
        row = VGA_HEIGHT - 1;
    }
    if (col >= VGA_WIDTH)
    {
        col = VGA_WIDTH - 1;
    }
    vga_row = row;
    vga_col = col;
    vga_update_hw_cursor();
}

void vga_putchar(char c)
{
    if (c == '\n')
    {
        vga_col = 0;
        vga_row++;
        if (vga_row >= VGA_HEIGHT)
        {
            vga_scroll();
        }
        vga_update_hw_cursor();
        return;
    }
    if (c == '\r')
    {
        vga_col = 0;
        vga_update_hw_cursor();
        return;
    }
    if (c == '\b')
    {
        if (vga_col > 0)
        {
            vga_col--;
        }
        else if (vga_row > 0)
        {
            vga_row--;
            vga_col = VGA_WIDTH - 1;
        }
        vga_buffer[vga_row * VGA_WIDTH + vga_col] = vga_make_entry(' ', vga_color);
        vga_update_hw_cursor();
        return;
    }
    if (c == '\t')
    {
        uint8_t next_tab = (uint8_t)((vga_col + 4) & ~3U);
        while (vga_col < next_tab && vga_col < VGA_WIDTH)
        {
            vga_putchar(' ');
        }
        return;
    }

    vga_buffer[vga_row * VGA_WIDTH + vga_col] = vga_make_entry(c, vga_color);
    vga_col++;
    if (vga_col >= VGA_WIDTH)
    {
        vga_col = 0;
        vga_row++;
        if (vga_row >= VGA_HEIGHT)
        {
            vga_scroll();
        }
    }
    vga_update_hw_cursor();
}

void vga_write(const char *str)
{
    if (str == NULL)
    {
        return;
    }
    while (*str != '\0')
    {
        vga_putchar(*str++);
    }
}

void vga_write_len(const char *str, size_t len)
{
    if (str == NULL)
    {
        return;
    }
    for (size_t i = 0; i < len; i++)
    {
        vga_putchar(str[i]);
    }
}

void vga_vprintf(const char *fmt, va_list ap)
{
    char buf[512];
    vsnprintf(buf, sizeof(buf), fmt, ap);
    vga_write(buf);
}

void vga_printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vga_vprintf(fmt, ap);
    va_end(ap);
}
