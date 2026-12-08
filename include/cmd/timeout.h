#ifndef CMD_TIMEOUT_H
#define CMD_TIMEOUT_H

#include <stdbool.h>
#include <stdint.h>

bool shell_timeout_extract(int *argc, char *argv[], uint32_t *seconds);
bool shell_timeout_start(uint32_t seconds);
void shell_timeout_end(void);
bool shell_timeout_active(void);
bool shell_timeout_expired(void);
bool shell_timeout_wait(void);

#endif /* CMD_TIMEOUT_H */
