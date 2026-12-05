#include "cmd/shell.h"
#include "lib/string.h"

static bool arg_quoted[SHELL_MAX_ARGS];

bool shell_arg_was_quoted(int index) {
    if (index < 0 || index >= SHELL_MAX_ARGS) {
        return false;
    }
    return arg_quoted[index];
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
        if (argc - 1 < SHELL_MAX_ARGS) {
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
