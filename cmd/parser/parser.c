#include "cmd/shell.h"
#include "lib/string.h"

static bool arg_quoted[SHELL_MAX_ARGS];

bool shell_arg_was_quoted(int index)
{
    if (index < 0 || index >= (int)SHELL_MAX_ARGS)
    {
        return false;
    }
    return arg_quoted[index];
}

bool shell_is_opt(const char *arg)
{
    return arg != NULL && arg[0] == '-' && arg[1] == '-' && arg[2] != '\0';
}

bool shell_opt_has(const char *arg, const char *opt)
{
    if (!shell_is_opt(arg) || opt == NULL || opt[0] == '\0')
    {
        return false;
    }
    size_t opt_len = strlen(opt);
    const char *p = arg + 2;
    while (*p != '\0')
    {
        const char *seg = p;
        while (*p != '\0' && *p != '-')
        {
            p++;
        }
        size_t seg_len = (size_t)(p - seg);
        if (seg_len == opt_len && strncmp(seg, opt, opt_len) == 0)
        {
            return true;
        }
        if (*p == '-')
        {
            p++;
        }
    }
    return false;
}

int shell_parse_line(const char *line, char *buf, size_t buf_size, char *argv[], int max_args)
{
    if (line == NULL || buf == NULL || argv == NULL || max_args <= 0 || buf_size == 0U)
    {
        return 0;
    }

    int argc = 0;
    size_t bi = 0U;
    const char *p = line;

    while (*p != '\0' && argc < max_args)
    {
        while (*p == ' ' || *p == '\t')
        {
            p++;
        }
        if (*p == '\0')
        {
            break;
        }

        if (bi + 1U >= buf_size)
        {
            break;
        }
        argv[argc++] = &buf[bi];

        bool in_quotes = false;
        bool in_angles = false;
        if (*p == '"')
        {
            in_quotes = true;
            p++;
        }
        if (argc - 1 < (int)SHELL_MAX_ARGS)
        {
            arg_quoted[argc - 1] = in_quotes;
        }

        while (*p != '\0')
        {
            if (in_quotes)
            {
                if (*p == '"')
                {
                    p++;
                    break;
                }
            }
            else
            {
                if (*p == '<')
                {
                    in_angles = true;
                }
                else if (*p == '>' && in_angles)
                {
                    in_angles = false;
                }
                else if (!in_angles && (*p == ' ' || *p == '\t'))
                {
                    break;
                }
            }
            if (bi + 1U < buf_size)
            {
                buf[bi++] = *p;
            }
            p++;
        }
        buf[bi++] = '\0';
    }

    return argc;
}

static bool is_opt_alpha(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static bool emit_token(char *out_buf, size_t out_buf_size, size_t *bi, char *out_argv[],
                       int *out_argc, int max_args, const char *prefix, const char *seg,
                       size_t seg_len)
{
    if (*out_argc >= max_args)
    {
        return false;
    }
    size_t plen = prefix ? strlen(prefix) : 0U;
    if (*bi + plen + seg_len + 1U > out_buf_size)
    {
        return false;
    }
    out_argv[(*out_argc)++] = &out_buf[*bi];
    if (plen > 0U)
    {
        memcpy(&out_buf[*bi], prefix, plen);
        *bi += plen;
    }
    if (seg_len > 0U)
    {
        memcpy(&out_buf[*bi], seg, seg_len);
        *bi += seg_len;
    }
    out_buf[(*bi)++] = '\0';
    return true;
}

int shell_normalize_options(int argc, char *argv[], char *out_buf, size_t out_buf_size,
                            char *out_argv[], int max_args)
{
    int out_argc = 0;
    size_t bi = 0U;
    bool in_opts = false;

    for (int i = 0; i < argc && out_argc < max_args; i++)
    {
        const char *arg = argv[i];
        bool is_double = (arg[0] == '-' && arg[1] == '-' && arg[2] != '\0');
        bool is_single_opt = (in_opts && arg[0] == '-' && is_opt_alpha(arg[1]));

        if (is_double)
        {
            in_opts = true;
        }

        if (is_double || is_single_opt)
        {
            const char *p = arg + (is_double ? 2U : 1U);
            while (*p != '\0' && out_argc < max_args)
            {
                const char *name = p;
                while (*p != '\0' && *p != '<' && *p != '-')
                {
                    p++;
                }
                size_t name_len = (size_t)(p - name);
                if (name_len > 0U)
                {
                    emit_token(out_buf, out_buf_size, &bi, out_argv, &out_argc, max_args, "--",
                               name, name_len);
                }
                if (*p == '<')
                {
                    p++;
                    const char *val = p;
                    while (*p != '\0' && *p != '>')
                    {
                        p++;
                    }
                    size_t val_len = (size_t)(p - val);
                    if (val_len > 0U)
                    {
                        emit_token(out_buf, out_buf_size, &bi, out_argv, &out_argc, max_args, NULL,
                                   val, val_len);
                    }
                    if (*p == '>')
                    {
                        p++;
                    }
                }
                if (*p == '-')
                {
                    p++;
                }
            }
        }
        else
        {
            emit_token(out_buf, out_buf_size, &bi, out_argv, &out_argc, max_args, NULL, arg,
                       strlen(arg));
        }
    }

    return out_argc;
}
