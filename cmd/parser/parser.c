#include "cmd/shell.h"
#include "lib/string.h"

static bool arg_quoted[SHELL_MAX_ARGS];

bool shell_arg_was_quoted(int index) {
    if (index < 0 || index >= (int)SHELL_MAX_ARGS) {
        return false;
    }
    return arg_quoted[index];
}

bool shell_is_opt(const char *arg) {
    return arg != NULL && arg[0] == '-' && arg[1] == '-' && arg[2] != '\0';
}

bool shell_opt_has(const char *arg, const char *opt) {
    if (!shell_is_opt(arg) || opt == NULL || opt[0] == '\0') {
        return false;
    }
    size_t opt_len = strlen(opt);
    const char *p = arg + 2;
    while (*p != '\0') {
        const char *seg = p;
        while (*p != '\0' && *p != '-') {
            p++;
        }
        size_t seg_len = (size_t)(p - seg);
        if (seg_len == opt_len && strncmp(seg, opt, opt_len) == 0) {
            return true;
        }
        if (*p == '-') {
            p++;
        }
    }
    return false;
}

int shell_parse_line(const char *line, char *buf, size_t buf_size,
                     char *argv[], int max_args) {
    if (line == NULL || buf == NULL || argv == NULL || max_args <= 0 ||
        buf_size == 0U) {
        return 0;
    }

    int argc = 0;
    size_t bi = 0U;
    const char *p = line;

    while (*p != '\0' && argc < max_args) {
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '\0') {
            break;
        }

        if (bi + 1U >= buf_size) {
            break;
        }
        argv[argc++] = &buf[bi];

        bool in_quotes = false;
        if (*p == '"') {
            in_quotes = true;
            p++;
        }
        if (argc - 1 < (int)SHELL_MAX_ARGS) {
            arg_quoted[argc - 1] = in_quotes;
        }

        while (*p != '\0') {
            if (in_quotes) {
                if (*p == '"') {
                    p++;
                    break;
                }
            } else if (*p == ' ' || *p == '\t') {
                break;
            }
            if (bi + 1U < buf_size) {
                buf[bi++] = *p;
            }
            p++;
        }
        buf[bi++] = '\0';
    }

    return argc;
}
