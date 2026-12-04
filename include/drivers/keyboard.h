#ifndef DRIVERS_KEYBOARD_H
#define DRIVERS_KEYBOARD_H

#include <stdbool.h>

void keyboard_init(void);
bool keyboard_has_char(void);
char keyboard_getchar(void);

#endif /* DRIVERS_KEYBOARD_H */
