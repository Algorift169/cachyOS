#ifndef CMD_SIGNAL_H
#define CMD_SIGNAL_H

#include <stdbool.h>

void shell_signal_begin_cmd(void);
void shell_signal_end_cmd(void);
void shell_signal_raise_int(void);
bool shell_signal_is_cmd_running(void);
bool shell_signal_interrupted(void);
void shell_signal_clear(void);

#endif /* CMD_SIGNAL_H */
