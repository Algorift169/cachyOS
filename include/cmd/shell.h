#ifndef CMD_SHELL_H
#define CMD_SHELL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SHELL_MAX_INPUT 256U
#define SHELL_MAX_ARGS 40U
#define SHELL_MAX_PATH 256U
#define SHELL_HISTORY_MAX 16U
#define SHELL_MAX_NAME 64U
#define SHELL_DEFAULT_CWD "/users/home/Desktop"
#define SHELL_HOME_DIR "/users/home"

void shell_init(void);
void shell_poll(void);
bool shell_execute_line(const char *line);
const char *shell_get_cwd(void);
bool shell_resolve_path(const char *input, char *out, size_t out_size);

int shell_parse_line(const char *line, char *buf, size_t buf_size, char *argv[], int max_args);
int shell_normalize_options(int argc, char *argv[], char *out_buf, size_t out_buf_size,
                            char *out_argv[], int max_args);
bool shell_arg_was_quoted(int index);
bool shell_is_opt(const char *arg);
bool shell_opt_has(const char *arg, const char *opt);

bool cmd_ls(int argc, char *argv[]);
bool cmd_cd(int argc, char *argv[]);
bool cmd_print(int argc, char *argv[]);
bool cmd_tree(int argc, char *argv[]);
bool cmd_proc(int argc, char *argv[]);
bool cmd_ps(int argc, char *argv[]);
bool cmd_services(int argc, char *argv[]);
bool cmd_meminfo(int argc, char *argv[]);
bool cmd_iostat(int argc, char *argv[]);
bool cmd_devinfo(int argc, char *argv[]);
bool cmd_top(int argc, char *argv[]);
bool cmd_scd(int argc, char *argv[]);
bool cmd_mkd(int argc, char *argv[]);
bool cmd_mkf(int argc, char *argv[]);
bool cmd_rm(int argc, char *argv[]);
bool cmd_ced(int argc, char *argv[]);
bool cmd_pg(int argc, char *argv[]);
bool cmd_user(int argc, char *argv[]);
bool cmd_cudo(int argc, char *argv[]);

#endif /* CMD_SHELL_H */
