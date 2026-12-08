#include "console/console.h"
#include "arch/x86/io.h"
#include "drivers/vga.h"
#include "kernel/process.h"
#include "kernel/scheduler.h"
#include "lib/format.h"
#include "lib/string.h"

static volatile uint16_t *const VGA_BUF = (volatile uint16_t *)VGA_MEMORY;

static char left_lines[CONSOLE_SCROLLBACK][CONSOLE_MAX_COLS + 1U];
static uint8_t left_colors[CONSOLE_SCROLLBACK];
static uint8_t left_cell_colors[CONSOLE_SCROLLBACK][CONSOLE_MAX_COLS];
static bool left_wrapped[CONSOLE_SCROLLBACK];
static uint32_t total_lines = 1U;
static uint32_t scroll_offset = 0U;
static uint32_t cur_col = 0U;
static uint8_t cur_color = 0x07U; /* Light grey on black */
static bool console_active = false;
static bool dashboard_visible = false;
static bool editor_active = false;

void console_set_editor_active(bool active) { editor_active = active; }
bool console_editor_active(void) { return editor_active; }

static uint8_t console_active_width(void) {
    return dashboard_visible ? CONSOLE_LEFT_COLS : CONSOLE_MAX_COLS;
}

static inline void vga_put_cell(uint8_t row, uint8_t col, char c, uint8_t color) {
    if (row >= CONSOLE_ROWS || col >= VGA_WIDTH) {
        return;
    }
    VGA_BUF[(uint32_t)row * VGA_WIDTH + col] =
        (uint16_t)(uint8_t)c | ((uint16_t)color << 8);
}

static void draw_panel_text(uint8_t row, uint8_t col_start, uint8_t width,
                            const char *text, uint8_t color) {
    size_t len = (text != NULL) ? strlen(text) : 0U;
    for (uint8_t i = 0; i < width; i++) {
        char ch = (i < len) ? text[i] : ' ';
        vga_put_cell(row, (uint8_t)(col_start + i), ch, color);
    }
}

static void draw_terminal_line(uint8_t row, uint32_t line_idx, uint8_t width) {
    size_t len = strlen(left_lines[line_idx]);
    for (uint8_t col = 0; col < width; col++) {
        bool has_char = col < len;
        char ch = has_char ? left_lines[line_idx][col] : ' ';
        uint8_t color = has_char ? left_cell_colors[line_idx][col]
                                 : left_colors[line_idx];
        vga_put_cell(row, col, ch, color);
    }
}

void console_update_cursor(uint8_t row, uint8_t col) {
    vga_set_cursor(row, col);
}

void console_clear_left(void) {
    memset(left_lines, 0, sizeof(left_lines));
        memset(left_cell_colors,
            vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK),
            sizeof(left_cell_colors));
    for (uint32_t i = 0; i < CONSOLE_SCROLLBACK; i++) {
        left_colors[i] = vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
        left_wrapped[i] = false;
    }
    total_lines = 1U;
    scroll_offset = 0U;
    cur_col = 0U;
    if (console_active) {
        console_render_left();
    }
}

void console_init(void) {
    vga_clear();
    cur_color = vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    dashboard_visible = false;
    console_active = true;
    console_clear_left();
    console_render_all();
}

void console_set_color(vga_color_t fg, vga_color_t bg) {
    cur_color = vga_entry_color(fg, bg);
}

void console_set_dashboard_visible(bool visible) {
    if (dashboard_visible == visible) {
        return;
    }
    dashboard_visible = visible;
    if (console_active) {
        console_render_all();
    }
}

bool console_dashboard_visible(void) {
    return dashboard_visible;
}

static void advance_line(bool wrapped) {
    if (total_lines < CONSOLE_SCROLLBACK) {
        total_lines++;
    } else {
        for (uint32_t i = 0; i < CONSOLE_SCROLLBACK - 1U; i++) {
                 memcpy(left_lines[i], left_lines[i + 1U], CONSOLE_MAX_COLS + 1U);
            memcpy(left_cell_colors[i], left_cell_colors[i + 1U],
                     CONSOLE_MAX_COLS);
            left_colors[i] = left_colors[i + 1U];
            left_wrapped[i] = left_wrapped[i + 1U];
        }
         memset(left_lines[CONSOLE_SCROLLBACK - 1U], 0,
             CONSOLE_MAX_COLS + 1U);
        memset(left_cell_colors[CONSOLE_SCROLLBACK - 1U], cur_color,
             CONSOLE_MAX_COLS);
        left_wrapped[CONSOLE_SCROLLBACK - 1U] = false;
    }
    left_colors[total_lines - 1U] = cur_color;
    memset(left_cell_colors[total_lines - 1U], cur_color, CONSOLE_MAX_COLS);
    left_wrapped[total_lines - 1U] = wrapped;
    cur_col = 0U;
}

void console_putc(char c) {
    if (c == '\r') {
        cur_col = 0U;
        return;
    }
    if (c == '\n') {
        advance_line(false);
        return;
    }
    if (c == '\b') {
        if (cur_col == 0U && total_lines > 1U &&
            left_wrapped[total_lines - 1U] &&
            left_lines[total_lines - 1U][0] == '\0') {
            total_lines--;
            left_wrapped[total_lines] = false;
            cur_col = console_active_width();
        }
        if (cur_col > 0U) {
            cur_col--;
            left_lines[total_lines - 1U][cur_col] = '\0';
        }
        return;
    }
    if (cur_col >= console_active_width()) {
        advance_line(true);
    }
    uint32_t idx = total_lines - 1U;
    left_lines[idx][cur_col] = c;
    left_cell_colors[idx][cur_col] = cur_color;
    cur_col++;
    left_lines[idx][cur_col] = '\0';
    left_colors[idx] = cur_color;
}

void console_write(const char *str) {
    if (str == NULL) {
        return;
    }
    for (size_t i = 0; str[i] != '\0'; i++) {
        console_putc(str[i]);
    }
    if (console_active) {
        console_render_left();
    }
}

void console_printf(const char *fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    console_write(buf);
}

void console_render_left(void) {
    if (editor_active) return;
    uint8_t width = console_active_width();
    uint8_t hdr_color = vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    draw_panel_text(0, 0, width, " CACHYOS TERMINAL", hdr_color);

    uint32_t max_scroll = (total_lines > CONSOLE_BODY_ROWS)
                              ? (total_lines - CONSOLE_BODY_ROWS)
                              : 0U;
    if (scroll_offset > max_scroll) {
        scroll_offset = max_scroll;
    }
    uint32_t start = max_scroll - scroll_offset;
    for (uint8_t r = 0; r < CONSOLE_BODY_ROWS; r++) {
        uint32_t line_idx = start + r;
        if (line_idx < total_lines) {
            draw_terminal_line((uint8_t)(r + 1U), line_idx, width);
        } else {
            draw_panel_text((uint8_t)(r + 1U), 0, width, "", cur_color);
        }
    }

    if (dashboard_visible) {
        uint8_t sep_color = vga_entry_color(VGA_COLOR_DARK_GREY, VGA_COLOR_BLACK);
        for (uint8_t r = 0; r < CONSOLE_ROWS; r++) {
            vga_put_cell(r, CONSOLE_SEP_COL, '|', sep_color);
        }
    }

    uint32_t vis_row = (total_lines - 1U) - start + 1U;
    uint8_t c_row = (vis_row < CONSOLE_ROWS) ? (uint8_t)vis_row : 24U;
    uint8_t c_col = (cur_col < width) ? (uint8_t)cur_col : (width - 1U);
    console_update_cursor(c_row, c_col);
}

void console_scroll(int32_t delta) {
    uint32_t flags = cpu_irq_save();
    uint32_t max_scroll = (total_lines > CONSOLE_BODY_ROWS)
                              ? (total_lines - CONSOLE_BODY_ROWS)
                              : 0U;
    if (delta > 0) {
        uint32_t d = (uint32_t)delta;
        scroll_offset = (scroll_offset + d > max_scroll) ? max_scroll : (scroll_offset + d);
    } else if (delta < 0) {
        uint32_t d = (uint32_t)(-delta);
        scroll_offset = (d >= scroll_offset) ? 0U : (scroll_offset - d);
    }
    console_render_left();
    cpu_irq_restore(flags);
}

void console_render_dashboard(void) {
    if (!dashboard_visible || editor_active) {
        return;
    }
    uint32_t flags = cpu_irq_save();
    scroll_offset = 0U;
    uint8_t hdr_color = vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    uint8_t lbl_color = vga_entry_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    uint8_t txt_color = vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    uint8_t run_color = vga_entry_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    uint8_t rdy_color = vga_entry_color(VGA_COLOR_YELLOW, VGA_COLOR_BLACK);

    char line[32];
    draw_panel_text(0, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS,
                    " SCHEDULER", hdr_color);

    snprintf(line, sizeof(line), "Policy: %-17s", scheduler_get_policy_name());
    draw_panel_text(1, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, line, lbl_color);

    snprintf(line, sizeof(line), "Run PID: %-4u", process_get_pid());
    draw_panel_text(2, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, line, txt_color);
    draw_panel_text(3, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, "", txt_color);

    draw_panel_text(4, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS,
                    "PID NAME     ST   PR", hdr_color);

    pcb_t *procs[PROCESS_MAX_PROCS];
    uint32_t count = process_list(procs, PROCESS_MAX_PROCS);
    uint8_t shown = 0U;
    for (uint32_t i = 0; i < count && shown < 6U; i++) {
        pcb_t *p = procs[i];
        if (p->state != PROC_RUNNING && p->state != PROC_READY) {
            continue;
        }
        char short_name[9];
        strncpy(short_name, p->name, 8U);
        short_name[8] = '\0';
        const char *st_str = (p->state == PROC_RUNNING) ? "RUN" : "RDY";
        snprintf(line, sizeof(line), "%-3u %-8s %-4s %u",
                 p->pid, short_name, st_str, p->priority);
        uint8_t c = (p->state == PROC_RUNNING) ? run_color : rdy_color;
        draw_panel_text((uint8_t)(5U + shown), CONSOLE_RIGHT_COL,
                        CONSOLE_RIGHT_COLS, line, c);
        shown++;
    }
    for (uint8_t i = shown; i < 6U; i++) {
        draw_panel_text((uint8_t)(5U + i), CONSOLE_RIGHT_COL,
                        CONSOLE_RIGHT_COLS, "", txt_color);
    }

    draw_panel_text(11, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, "", txt_color);
    draw_panel_text(12, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS,
                    "Gantt:", lbl_color);
    sched_gantt_entry_t gantt[8];
    uint32_t gcount = scheduler_get_gantt(gantt, 8U);
    char gline[32];
    size_t gp = 0U;
    for (uint32_t i = 0; i < gcount && gp + 5U < CONSOLE_RIGHT_COLS; i++) {
        int n = snprintf(gline + gp, sizeof(gline) - gp, "P%u|", gantt[i].pid);
        if (n > 0) {
            gp += (size_t)n;
        }
    }
    if (gp == 0U) {
        strncpy(gline, "(idle)", sizeof(gline));
    }
    draw_panel_text(13, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, gline, txt_color);
    draw_panel_text(14, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, "", txt_color);

    sched_stats_t st;
    scheduler_get_stats(&st);
    draw_panel_text(15, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS,
                    "Stats:", lbl_color);
    snprintf(line, sizeof(line), "Ticks: %-10u", (uint32_t)st.total_ticks);
    draw_panel_text(16, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, line, txt_color);

    snprintf(line, sizeof(line), "Busy : %-10u", (uint32_t)st.busy_ticks);
    draw_panel_text(17, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, line, txt_color);

    snprintf(line, sizeof(line), "CSW  : %-5u Pre: %-4u",
             st.total_context_switches, st.total_preemptions);
    draw_panel_text(18, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, line, txt_color);

    snprintf(line, sizeof(line), "Done : %-5u", st.completed_processes);
    draw_panel_text(19, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, line, txt_color);

    uint32_t avg_w = st.completed_processes
                         ? ((uint32_t)st.sum_waiting_ticks / st.completed_processes)
                         : 0U;
    uint32_t avg_t = st.completed_processes
                         ? ((uint32_t)st.sum_turnaround_ticks / st.completed_processes)
                         : 0U;
    snprintf(line, sizeof(line), "Wait : %-3ut  Turn: %-3ut", avg_w, avg_t);
    draw_panel_text(20, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, line, txt_color);

    for (uint8_t r = 21; r < CONSOLE_ROWS; r++) {
        draw_panel_text(r, CONSOLE_RIGHT_COL, CONSOLE_RIGHT_COLS, "", txt_color);
    }

    cpu_irq_restore(flags);
}

void console_render_all(void) {
    console_render_left();
    console_render_dashboard();
}
