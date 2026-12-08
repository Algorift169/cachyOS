#include "arch/x86/io.h"
#include "cmd/shell.h"
#include "cmd/signal.h"
#include "console/console.h"
#include "drivers/keyboard.h"
#include "drivers/vga.h"
#include "fs/cfs.h"
#include "fs/vfs.h"
#include "kernel/cudo_auth.h"
#include "kernel/session.h"
#include "lib/format.h"
#include "lib/string.h"
#include "mm/heap.h"

#define CED_MAX_SIZE (CFS_DIRECT_BLOCKS * CFS_BLOCK_SIZE)
#define CED_ROWS 21U
static volatile uint16_t *const cells = (volatile uint16_t *)VGA_MEMORY;
static void draw_cell(uint32_t r, uint32_t c, char ch, uint8_t color)
{
    cells[r * VGA_WIDTH + c] = (uint16_t)(uint8_t)ch | ((uint16_t)color << 8);
}
static void draw_bar(uint32_t row, const char *s, uint8_t color)
{
    for (uint32_t c = 0; c < VGA_WIDTH; c++)
        draw_cell(row, c, (s && s[c]) ? s[c] : ' ', color);
}
static void draw_editor(const char *b, uint32_t n, uint32_t cur, uint32_t top, const char *name,
                        bool dirty, bool ro, const char *msg)
{
    uint8_t normal = vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK),
            head = vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    char line[96];
    snprintf(line, sizeof(line), " CACHY EDITOR v1.0  %.48s", name);
    draw_bar(0, line, head);
    uint32_t cl = 0, cc = 0;
    for (uint32_t i = 0; i < cur && i < n; i++)
    {
        if (b[i] == '\n')
        {
            cl++;
            cc = 0;
        }
        else
            cc++;
    }
    uint32_t hscroll = cc > VGA_WIDTH - 7U ? cc - (VGA_WIDTH - 7U) : 0;
    uint32_t ln = 0, start = 0;
    for (uint32_t row = 0; row < CED_ROWS; row++)
    {
        uint32_t wanted = top + row;
        while (ln < wanted && start < n)
        {
            if (b[start++] == '\n')
                ln++;
        }
        snprintf(line, sizeof(line), "%4u |", wanted + 1U);
        for (uint32_t x = 0; x < 6; x++)
            draw_cell(row + 1U, x, line[x], vga_entry_color(VGA_COLOR_DARK_GREY, VGA_COLOR_BLACK));
        uint32_t p = start, col = 0;
        while (p < n && b[p] != '\n')
        {
            if (col >= hscroll && col - hscroll < VGA_WIDTH - 6U)
                draw_cell(row + 1U, 6U + col - hscroll, b[p], normal);
            p++;
            col++;
        }
        uint32_t end_col = (col > hscroll) ? (6U + col - hscroll) : 6U;
        for (uint32_t x = end_col; x < VGA_WIDTH; x++)
            draw_cell(row + 1U, x, ' ', normal);
    }
    snprintf(line, sizeof(line), " FILE: %.34s  LINE:%u COL:%u %s %s", name, cl + 1U, cc + 1U,
             ro      ? "READ ONLY"
             : dirty ? "MODIFIED"
                     : "SAVED",
             msg ? msg : "");
    draw_bar(22, line, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY));
    draw_bar(23, " CTRL+S Save | CTRL+E Exit | CTRL+H Help | arrows navigate", head);
    uint32_t cr = cl - top + 1U;
    if (cr >= CED_ROWS + 1U)
        cr = CED_ROWS;
    uint32_t cx = 6U + cc - hscroll;
    vga_set_cursor((uint8_t)cr, (uint8_t)cx);
}
static bool save_buffer(const char *path, const char *b, uint32_t n)
{
    bool protected = (strncmp(path, "/system", 7) == 0 || strncmp(path, "/cudo", 5) == 0 ||
                      strncmp(path, "/boot", 5) == 0 || strncmp(path, "/recovery", 9) == 0);
    if (protected)
    {
        if (!session_active() || !session_is_root() || !cudo_require_authorization())
            return false;
    }
    int fd = vfs_open(path, VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
    if (fd < 0)
        return false;
    uint32_t pos = 0;
    while (pos < n)
    {
        int32_t w = vfs_write(fd, b + pos, n - pos);
        if (w <= 0)
        {
            vfs_close(fd);
            return false;
        }
        pos += (uint32_t)w;
    }
    vfs_close(fd);
    return pos == n && vfs_sync(path);
}
static void ced_log(const char *path, const char *tag, const char *msg)
{
    int fd = vfs_open(path, VFS_O_WRONLY | VFS_O_CREAT | VFS_O_APPEND);
    if (fd < 0)
        return;
    char line[160];
    snprintf(line, sizeof(line), "[%s] %s\n", tag, msg);
    vfs_write(fd, line, (uint32_t)strlen(line));
    vfs_close(fd);
    vfs_sync(path);
}
static void help_screen(void)
{
    vga_clear();
    draw_bar(0, " CACHY EDITOR HELP", vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE));
    draw_bar(2, " Ctrl+S  Save file", 0x07);
    draw_bar(3, " Ctrl+E  Exit (S save / D discard / C cancel if modified)", 0x07);
    draw_bar(4, " Ctrl+H  Return to editor", 0x07);
    draw_bar(5, " Arrows  Move cursor", 0x07);
    draw_bar(6, " Home/End  Line start/end", 0x07);
    draw_bar(7, " Enter, Tab, Backspace, Delete  Edit text", 0x07);
    draw_bar(9, " Press any key to return", 0x07);
    keyboard_event_t e;
    while (!keyboard_get_event(&e))
        cpu_hlt();
}
static void print_ced_help(void)
{
    console_write("CACHY EDITOR (CED)\n\nUSAGE:\n  ced [--readonly] [file]\n\nKEYS:\n  Ctrl+S Save "
                  "| Ctrl+E Exit | Ctrl+H Help\n  Arrow keys navigate | Home/End line bounds\n  "
                  "Enter newline | Tab indent | Backspace/Delete edit\n\nLIMITS:\n  CFS currently "
                  "limits files to 40 KiB. Save overwrites in place;\n  CFS has no atomic-replace "
                  "operation. Recovery and undo are not yet available.\n");
}
static bool prompt_save_as(char *out_path, uint32_t cap, char *msg, uint32_t msg_cap)
{
    char input[96];
    uint32_t len = 0;
    input[0] = '\0';

    for (;;)
    {
        char bar[VGA_WIDTH + 1];
        snprintf(bar, sizeof(bar), " SAVE AS (default .txt): %s_", input);
        draw_bar(10, bar, 0x70);
        uint32_t cx = (uint32_t)strlen(bar);
        if (cx > 0 && cx <= VGA_WIDTH)
        {
            vga_set_cursor(10, (uint8_t)(cx - 1U));
        }

        keyboard_event_t e;
        if (!keyboard_get_event(&e))
        {
            cpu_hlt();
            continue;
        }
        if (!e.pressed)
        {
            continue;
        }
        if (e.key == KEY_ESCAPE)
        {
            strncpy(msg, " SAVE CANCELLED", msg_cap);
            msg[msg_cap - 1U] = '\0';
            return false;
        }
        if (e.key != KEY_CHAR || e.ctrl)
        {
            continue;
        }
        char c = e.character;
        if (c == '\b')
        {
            if (len > 0U)
            {
                input[--len] = '\0';
            }
        }
        else if (c == '\n')
        {
            if (len == 0U)
            {
                strncpy(msg, " EMPTY FILENAME", msg_cap);
                msg[msg_cap - 1U] = '\0';
                return false;
            }
            const char *slash = strrchr(input, '/');
            const char *base = slash ? (slash + 1) : input;
            if (!strchr(base, '.') && len + 4U < sizeof(input))
            {
                strncpy(input + len, ".txt", sizeof(input) - len);
                input[sizeof(input) - 1U] = '\0';
            }
            if (!shell_resolve_path(input, out_path, cap))
            {
                strncpy(msg, " INVALID PATH", msg_cap);
                msg[msg_cap - 1U] = '\0';
                return false;
            }
            vfs_stat_t st;
            if (vfs_stat(out_path, &st) && st.type == VFS_TYPE_DIR)
            {
                strncpy(msg, " TARGET IS A DIR", msg_cap);
                msg[msg_cap - 1U] = '\0';
                return false;
            }
            return true;
        }
        else if (c >= ' ' && c <= '~' && len + 1U < sizeof(input) - 4U)
        {
            input[len++] = c;
            input[len] = '\0';
        }
    }
}

bool cmd_ced(int argc, char *argv[])
{
    bool ro = false;
    const char *arg = NULL;
    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--help"))
        {
            print_ced_help();
            return true;
        }
        else if (!strcmp(argv[i], "--readonly"))
            ro = true;
        else if (!strcmp(argv[i], "--recover"))
        {
            console_write("ced: no recovery sessions are available yet\n");
            return false;
        }
        else if (!arg)
            arg = argv[i];
        else
        {
            console_write("ced: only one file can be opened at a time\n");
            return false;
        }
    }
    char path[SHELL_MAX_PATH];
    if (arg && !shell_resolve_path(arg, path, sizeof(path)))
    {
        console_write("ced: invalid path\n");
        return false;
    }
    vfs_stat_t st;
    bool exists = arg && vfs_stat(path, &st);
    if (exists && st.type != VFS_TYPE_FILE)
    {
        console_write("ced: target is a directory, not a regular file\n");
        return false;
    }
    if (ro && !exists)
    {
        console_write("ced: read-only target does not exist\n");
        return false;
    }
    if (arg && !exists)
    {
        char parent[SHELL_MAX_PATH];
        strncpy(parent, path, sizeof(parent) - 1U);
        parent[sizeof(parent) - 1U] = 0;
        char *s = strrchr(parent, '/');
        if (!s)
        {
            console_write("ced: invalid path\n");
            return false;
        }
        if (s == parent)
            s[1] = 0;
        else
            *s = 0;
        if (!vfs_stat(parent, &st) || st.type != VFS_TYPE_DIR)
        {
            console_write("ced: parent directory does not exist\n");
            return false;
        }
        if (!save_buffer(path, "", 0))
        {
            console_write("ced: cannot create file\n");
            return false;
        }
    }
    uint32_t cap = 1024U, len = 0, cur = 0, top = 0;
    char *buf = kmalloc(cap);
    if (!buf)
    {
        console_write("ced: out of memory\n");
        return false;
    }
    if (exists)
    {
        int fd = vfs_open(path, VFS_O_RDONLY);
        if (fd < 0)
        {
            kfree(buf);
            console_write("ced: cannot read file (permission denied or I/O error)\n");
            return false;
        }
        while (len < st.size)
        {
            if (len == cap)
            {
                uint32_t nc = cap * 2U;
                if (nc > CED_MAX_SIZE)
                    nc = CED_MAX_SIZE;
                if (nc <= cap)
                {
                    vfs_close(fd);
                    kfree(buf);
                    console_write("ced: file exceeds 40 KiB CFS limit\n");
                    return false;
                }
                char *nb = krealloc(buf, nc);
                if (!nb)
                {
                    vfs_close(fd);
                    kfree(buf);
                    console_write("ced: out of memory loading file\n");
                    return false;
                }
                buf = nb;
                cap = nc;
            }
            int32_t nr = vfs_read(fd, buf + len, cap - len);
            if (nr <= 0)
            {
                vfs_close(fd);
                kfree(buf);
                console_write("ced: file read failed\n");
                return false;
            }
            len += (uint32_t)nr;
        }
        vfs_close(fd);
    }
    bool has_file = (arg != NULL);
    const char *name = has_file ? path : "[untitled]";
    ced_log("/users/home/Apps/ced/app.log", "ced",
            has_file ? "opened file" : "opened untitled buffer");
    ced_log("/users/home/Apps/ced/os.msg", "kernel", "ced session started");
    bool dirty = false, exit = false, keep_col = false;
    uint32_t preferred_col = 0;
    char msg[32] = "";
    keyboard_event_t stale;
    while (keyboard_get_event(&stale))
    {
    }
    bool dashboard = console_dashboard_visible();
    console_set_editor_active(true);
    console_set_dashboard_visible(false);
    vga_clear();
    while (!exit && !shell_signal_interrupted())
    {
        draw_editor(buf, len, cur, top, name, dirty, ro, msg);
        msg[0] = 0;
        keyboard_event_t e;
        if (!keyboard_get_event(&e))
        {
            cpu_hlt();
            continue;
        }
        if (!e.pressed)
            continue;
        if (e.key == KEY_CHAR && e.ctrl)
        {
            if (e.character == 19)
            {
                if (ro)
                {
                    strncpy(msg, " READ ONLY", sizeof(msg));
                    continue;
                }
                if (!has_file)
                {
                    if (!prompt_save_as(path, sizeof(path), msg, sizeof(msg)))
                        continue;
                    has_file = true;
                    name = path;
                }
                if (save_buffer(path, buf, len))
                {
                    dirty = false;
                    strncpy(msg, " [OK] SAVED", sizeof(msg));
                    ced_log("/users/home/Apps/ced/app.log", "ced", "saved file");
                    ced_log("/users/home/Apps/ced/os.msg", "kernel", "vfs_sync completed for ced");
                }
                else
                {
                    strncpy(msg, " [ERROR] SAVE FAILED", sizeof(msg));
                    ced_log("/users/home/Apps/ced/app.log", "ced", "save failed");
                }
            }
            else if (e.character == 5)
            {
                if (!dirty)
                    exit = true;
                else
                {
                    draw_bar(10, " UNSAVED: [S] save+exit  [D] discard  [C] cancel", 0x70);
                    for (;;)
                    {
                        keyboard_event_t a;
                        if (!keyboard_get_event(&a))
                        {
                            cpu_hlt();
                            continue;
                        }
                        if (!a.pressed)
                            continue;
                        if (a.key == KEY_ESCAPE)
                            break;
                        if (a.key != KEY_CHAR || a.ctrl)
                            continue;
                        char c = a.character;
                        if (c == 's' || c == 'S')
                        {
                            if (!has_file)
                            {
                                if (prompt_save_as(path, sizeof(path), msg, sizeof(msg)))
                                {
                                    has_file = true;
                                    name = path;
                                }
                            }
                            if (has_file && save_buffer(path, buf, len))
                            {
                                dirty = false;
                                exit = true;
                            }
                            else if (msg[0] == '\0')
                            {
                                strncpy(msg, " SAVE FAILED", sizeof(msg));
                            }
                            break;
                        }
                        if (c == 'd' || c == 'D')
                        {
                            exit = true;
                            break;
                        }
                        if (c == 'c' || c == 'C')
                            break;
                    }
                }
            }
            else if (e.character == 8)
            {
                help_screen();
            }
            else if (e.character == 1)
            {
                while (cur && buf[cur - 1] != '\n')
                    cur--;
                keep_col = false;
            }
            continue;
        }
        if (e.key == KEY_CHAR)
        {
            char c = e.character;
            keep_col = false;
            if (ro)
                continue;
            if (c == '\b')
            {
                if (cur)
                {
                    memmove(buf + cur - 1, buf + cur, len - cur);
                    --cur;
                    --len;
                    dirty = true;
                }
            }
            else if (c == '\n' || c == '\t' || (c >= ' ' && c <= '~'))
            {
                if (len >= CED_MAX_SIZE)
                {
                    strncpy(msg, " BUFFER LIMIT", sizeof(msg));
                    continue;
                }
                if (len == cap)
                {
                    uint32_t nc = cap * 2U;
                    if (nc > CED_MAX_SIZE)
                        nc = CED_MAX_SIZE;
                    char *nb = krealloc(buf, nc);
                    if (!nb)
                    {
                        strncpy(msg, " OUT OF MEMORY", sizeof(msg));
                        continue;
                    }
                    buf = nb;
                    cap = nc;
                }
                memmove(buf + cur + 1, buf + cur, len - cur);
                buf[cur++] = c;
                len++;
                dirty = true;
            }
            continue;
        }
        if (e.key == KEY_LEFT)
        {
            if (cur)
                cur--;
            keep_col = false;
        }
        else if (e.key == KEY_RIGHT)
        {
            if (cur < len)
                cur++;
            keep_col = false;
        }
        else if (e.key == KEY_HOME)
        {
            while (cur && buf[cur - 1] != '\n')
                cur--;
            keep_col = false;
        }
        else if (e.key == KEY_END)
        {
            while (cur < len && buf[cur] != '\n')
                cur++;
            keep_col = false;
        }
        else if (e.key == KEY_DELETE && !ro && cur < len)
        {
            memmove(buf + cur, buf + cur + 1, len - cur - 1);
            len--;
            dirty = true;
            keep_col = false;
        }
        else if (e.key == KEY_UP || e.key == KEY_DOWN)
        {
            uint32_t stp = cur;
            while (stp && buf[stp - 1] != '\n')
                stp--;
            if (!keep_col)
                preferred_col = cur - stp;
            if (e.key == KEY_UP && stp)
            {
                uint32_t p = stp - 1;
                while (p && buf[p - 1] != '\n')
                    p--;
                uint32_t end = p;
                while (end < len && buf[end] != '\n')
                    end++;
                cur = p + preferred_col;
                if (cur > end)
                    cur = end;
            }
            else if (e.key == KEY_DOWN)
            {
                uint32_t p = cur;
                while (p < len && buf[p] != '\n')
                    p++;
                if (p < len)
                {
                    uint32_t q = p + 1, end = q;
                    while (end < len && buf[end] != '\n')
                        end++;
                    cur = q + preferred_col;
                    if (cur > end)
                        cur = end;
                }
            }
            keep_col = true;
        }
        else if (e.key == KEY_PAGE_UP)
        {
            top = top > CED_ROWS ? top - CED_ROWS : 0;
        }
        else if (e.key == KEY_PAGE_DOWN)
        {
            top += CED_ROWS;
        }
        uint32_t line = 0;
        for (uint32_t i = 0; i < cur; i++)
            if (buf[i] == '\n')
                line++;
        if (line < top)
            top = line;
        else if (line >= top + CED_ROWS)
            top = line - CED_ROWS + 1U;
    }
    kfree(buf);
    ced_log("/users/home/Apps/ced/app.log", "ced", "exited");
    ced_log("/users/home/Apps/ced/os.msg", "kernel", "ced session ended");
    while (keyboard_has_char())
        (void)keyboard_getchar();
    console_set_editor_active(false);
    console_set_dashboard_visible(dashboard);
    console_render_all();
    return true;
}
