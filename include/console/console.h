#ifndef CONSOLE_CONSOLE_H
#define CONSOLE_CONSOLE_H

#include "drivers/vga.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CONSOLE_LEFT_COLS   54U
#define CONSOLE_MAX_COLS    VGA_WIDTH
#define CONSOLE_SEP_COL     54U
#define CONSOLE_RIGHT_COL   55U
#define CONSOLE_RIGHT_COLS  25U
#define CONSOLE_ROWS        25U
#define CONSOLE_BODY_ROWS   24U
#define CONSOLE_SCROLLBACK  256U

void console_init(void);
void console_clear_left(void);
void console_set_color(vga_color_t fg, vga_color_t bg);
void console_set_dashboard_visible(bool visible);
bool console_dashboard_visible(void);
void console_putc(char c);
void console_write(const char *str);
void console_printf(const char *fmt, ...);
void console_render_left(void);
void console_scroll(int32_t delta);
void console_render_dashboard(void);
void console_render_all(void);
void console_update_cursor(uint8_t row, uint8_t col);
void console_set_editor_active(bool active);
bool console_editor_active(void);

#endif /* CONSOLE_CONSOLE_H */
