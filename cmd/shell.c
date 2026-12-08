#include "cmd/shell.h"
#include "cmd/commands/user/user_cmd.h"
#include "cmd/signal.h"
#include "cmd/timeout.h"
#include "console/console.h"
#include "drivers/keyboard.h"
#include "drivers/timer.h"
#include "kernel/cudo_auth.h"
#include "kernel/session.h"
#include "lib/format.h"
#include "lib/string.h"
#include "kernel/session.h"

char shell_cwd[SHELL_MAX_PATH] = SHELL_DEFAULT_CWD;

static char input_buf[SHELL_MAX_INPUT];
static size_t input_len = 0U;

static char history[SHELL_HISTORY_MAX][SHELL_MAX_INPUT];
static uint32_t history_count = 0U;

static void record_history(const char *line)
{
    if (line == NULL || line[0] == '\0')
    {
        return;
    }
    if (history_count < SHELL_HISTORY_MAX)
    {
        strncpy(history[history_count], line, SHELL_MAX_INPUT - 1U);
        history[history_count][SHELL_MAX_INPUT - 1U] = '\0';
        history_count++;
    }
    else
    {
        for (uint32_t i = 0; i < SHELL_HISTORY_MAX - 1U; i++)
        {
            memcpy(history[i], history[i + 1U], SHELL_MAX_INPUT);
        }
        strncpy(history[SHELL_HISTORY_MAX - 1U], line, SHELL_MAX_INPUT - 1U);
        history[SHELL_HISTORY_MAX - 1U][SHELL_MAX_INPUT - 1U] = '\0';
    }
}

static void print_prompt(void)
{
    console_set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    console_printf("@cachyOS (%s)\n=> ", shell_cwd);
    console_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK);
}

const char *shell_get_cwd(void)
{
    return shell_cwd;
}

bool shell_resolve_path(const char *input, char *out, size_t out_size)
{
    if (input == NULL || out == NULL || out_size < 2U)
    {
        return false;
    }

    char raw[SHELL_MAX_PATH];
    if (input[0] == '\0' || strcmp(input, "~") == 0)
    {
        strncpy(raw, SHELL_HOME_DIR, sizeof(raw) - 1U);
        raw[sizeof(raw) - 1U] = '\0';
    }
    else if (strncmp(input, "~/", 2U) == 0)
    {
        snprintf(raw, sizeof(raw), "%s/%s", SHELL_HOME_DIR, input + 2);
    }
    else if (input[0] == '/')
    {
        strncpy(raw, input, sizeof(raw) - 1U);
        raw[sizeof(raw) - 1U] = '\0';
    }
    else
    {
        if (strcmp(shell_cwd, "/") == 0)
        {
            snprintf(raw, sizeof(raw), "/%s", input);
        }
        else
        {
            snprintf(raw, sizeof(raw), "%s/%s", shell_cwd, input);
        }
    }

    /* Normalize '.', '..', and duplicate slashes without modifying raw. */
    char segs[32][SHELL_MAX_NAME];
    int nsegs = 0;
    const char *p = raw;
    while (*p != '\0')
    {
        while (*p == '/')
        {
            p++;
        }
        if (*p == '\0')
        {
            break;
        }
        const char *start = p;
        while (*p != '\0' && *p != '/')
        {
            p++;
        }
        size_t seg_len = (size_t)(p - start);
        if (seg_len == 1U && start[0] == '.')
        {
            continue;
        }
        if (seg_len == 2U && start[0] == '.' && start[1] == '.')
        {
            if (nsegs > 0)
            {
                nsegs--;
            }
            continue;
        }
        if (nsegs < 32 && seg_len < SHELL_MAX_NAME)
        {
            memcpy(segs[nsegs], start, seg_len);
            segs[nsegs][seg_len] = '\0';
            nsegs++;
        }
        else
        {
            return false;
        }
    }

    if (nsegs == 0)
    {
        out[0] = '/';
        out[1] = '\0';
        return true;
    }

    size_t pos = 0U;
    for (int i = 0; i < nsegs; i++)
    {
        size_t slen = strlen(segs[i]);
        if (pos + 1U + slen >= out_size)
        {
            return false;
        }
        out[pos++] = '/';
        memcpy(out + pos, segs[i], slen);
        pos += slen;
    }
    out[pos] = '\0';
    return true;
}

bool shell_execute_line(const char *line)
{
    char raw_buf[SHELL_MAX_INPUT];
    char *raw_argv[SHELL_MAX_ARGS];
    int raw_argc = shell_parse_line(line, raw_buf, sizeof(raw_buf), raw_argv, SHELL_MAX_ARGS);
    if (raw_argc == 0)
    {
        return true;
    }

    char buf[SHELL_MAX_INPUT * 2U];
    char *argv[SHELL_MAX_ARGS];
    int argc = shell_normalize_options(raw_argc, raw_argv, buf, sizeof(buf), argv, SHELL_MAX_ARGS);
    if (argc == 0)
    {
        return true;
    }

    uint32_t timeout_seconds = 0U;
    if (!shell_timeout_extract(&argc, argv, &timeout_seconds))
    {
        console_write("timeout: invalid duration (use --timeout<seconds>)\n");
        return false;
    }

    record_history(line);

    shell_signal_begin_cmd();
    if (!shell_timeout_start(timeout_seconds))
    {
        shell_signal_end_cmd();
        console_write("timeout: timer unavailable\n");
        return false;
    }

    bool ok = false;
    if (strcmp(argv[0], "ls") == 0)
    {
        ok = cmd_ls(argc, argv);
    }
    else if (strcmp(argv[0], "cd") == 0)
    {
        ok = cmd_cd(argc, argv);
    }
    else if (strcmp(argv[0], "print") == 0)
    {
        ok = cmd_print(argc, argv);
    }
    else if (strcmp(argv[0], "tree") == 0)
    {
        ok = cmd_tree(argc, argv);
    }
    else if (strcmp(argv[0], "proc") == 0)
    {
        ok = cmd_proc(argc, argv);
    }
    else if (strcmp(argv[0], "ps") == 0)
    {
        ok = cmd_ps(argc, argv);
    }
    else if (strcmp(argv[0], "services") == 0 || strcmp(argv[0], "service") == 0)
    {
        ok = cmd_services(argc, argv);
    }
    else if (strcmp(argv[0], "meminfo") == 0)
    {
        ok = cmd_meminfo(argc, argv);
    }
    else if (strcmp(argv[0], "iostat") == 0)
    {
        ok = cmd_iostat(argc, argv);
    }
    else if (strcmp(argv[0], "devinfo") == 0)
    {
        ok = cmd_devinfo(argc, argv);
    }
    else if (strcmp(argv[0], "top") == 0)
    {
        ok = cmd_top(argc, argv);
    }
    else if (strcmp(argv[0], "scd") == 0)
    {
        ok = cmd_scd(argc, argv);
    }
    else if (strcmp(argv[0], "mkd") == 0)
    {
        ok = cmd_mkd(argc, argv);
    }
    else if (strcmp(argv[0], "mkf") == 0)
    {
        ok = cmd_mkf(argc, argv);
    }
    else if (strcmp(argv[0], "rm") == 0)
    {
        ok = cmd_rm(argc, argv);
    }
    else if (strcmp(argv[0], "ced") == 0)
    {
        ok = cmd_ced(argc, argv);
    }
    else if (strcmp(argv[0], "user") == 0)
    {
        ok = cmd_user(argc, argv);
    }
    else if (strcmp(argv[0], "cudo") == 0)
    {
        ok = cmd_cudo(argc, argv);
    }
    else if (strcmp(argv[0], "logout") == 0)
    {
        session_logout();
        cudo_session_set_authorized(false);
        console_write("Session ended. Reauthentication required.\n");
        ok = true;
    }
    else if (strcmp(argv[0], "pg") == 0)
    {
        ok = cmd_pg(argc, argv);
    }
    else if (strcmp(argv[0], "clear") == 0)
    {
        console_clear_left();
        ok = true;
    }
    else if (strcmp(argv[0], "help") == 0)
    {
        console_write("Available commands:\n");
        console_write("  ls [path]    List directory\n");
        console_write("  cd [path]    Change directory\n");
        console_write("  print <text> Print text\n");
        console_write("  tree [path]  Show directory tree\n");
        console_write("  proc         Show active processes\n");
        console_write("  ps / top     Process & resource table\n");
        console_write("  services     Manage system services\n");
        console_write("  meminfo      Memory statistics\n");
        console_write("  pg           Paging inspection & diagnostics\n");
        console_write("  iostat       I/O & blackhole stats\n");
        console_write("  devinfo      Detected devices\n");
        console_write("  scd          Scheduling control & demo\n");
        console_write("  mkd, mkf, rm Native filesystem commands\n");
        console_write("  ced          Cachy Editor\n");
        console_write("  user add|list|remove\n");
        console_write("  cudo [command] Authenticate root administration\n");
        console_write("  logout       End current authenticated session\n");
        console_write("  Global:     <command> --timeout<seconds>\n");
        console_write("              <command> --timeout <seconds>\n");
        console_write("  clear        Clear terminal\n");
        ok = true;
    }
    else
    {
        console_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
        console_printf("Unknown command: '%s'\n", argv[0]);
        console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
        ok = false;
    }

    if (timeout_seconds > 0U)
    {
        (void)shell_timeout_wait();
    }

    bool timed_out = shell_timeout_expired();
    if (timed_out)
    {
        console_printf("Command timed out after %u seconds.\n", timeout_seconds);
    }
    else if (shell_signal_interrupted())
    {
        console_write("^C\n");
    }
    shell_timeout_end();
    shell_signal_end_cmd();
    return ok;
}

void shell_init(void)
{
    strncpy(shell_cwd, SHELL_DEFAULT_CWD, sizeof(shell_cwd) - 1U);
    shell_cwd[sizeof(shell_cwd) - 1U] = '\0';
    input_len = 0U;
    input_buf[0] = '\0';
    if (session_active())
    {
        console_write("  /\\_/\\  Welcome ");
        console_write(session_username());
        console_write("\n ( o.o ) UID=");
        console_printf("%03u  TYPE=%s\n",
                       session_uid(),
                       session_is_root() ? "ROOT" : "GUEST");
        console_write("  > ^ <\n");
        console_write("Type 'help' for available commands.\n");
    }
    else
    {
        console_write("CachyOS Interactive Console v0.1\n");
        console_write("Type 'help' for available commands.\n");
    }
    print_prompt();
}

void shell_poll(void)
{
    keyboard_event_t ev;
    while (keyboard_get_event(&ev))
    {
        if (ev.pressed && ev.ctrl && ev.key == KEY_UP)
        {
            console_scroll(3);
        }
        else if (ev.pressed && ev.ctrl && ev.key == KEY_DOWN)
        {
            console_scroll(-3);
        }
    }
    while (keyboard_has_char())
    {
        char c = keyboard_getchar();
        if (c == '\n' || c == '\r')
        {
            console_write("\n");
            console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
            input_buf[input_len] = '\0';
            (void)shell_execute_line(input_buf);
            input_len = 0U;
            input_buf[0] = '\0';
            print_prompt();
        }
        else if (c == 0x03)
        {
            console_write("^C\n");
            input_len = 0U;
            input_buf[0] = '\0';
            print_prompt();
        }
        else if (c == '\b')
        {
            if (input_len > 0U)
            {
                input_len--;
                input_buf[input_len] = '\0';
                console_write("\b");
            }
        }
        else if (c >= ' ' && c <= '~')
        {
            if (input_len + 1U < SHELL_MAX_INPUT)
            {
                input_buf[input_len++] = c;
                input_buf[input_len] = '\0';
                char s[2] = {c, '\0'};
                console_write(s);
            }
        }
    }
}
