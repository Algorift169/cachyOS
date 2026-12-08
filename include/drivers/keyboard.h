#ifndef DRIVERS_KEYBOARD_H
#define DRIVERS_KEYBOARD_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    KEY_NONE = 0,
    KEY_CHAR,
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_HOME,
    KEY_END,
    KEY_PAGE_UP,
    KEY_PAGE_DOWN,
    KEY_DELETE,
    KEY_ESCAPE
} keyboard_key_t;
typedef struct
{
    keyboard_key_t key;
    char character;
    bool pressed, ctrl, shift, alt, extended;
} keyboard_event_t;
bool keyboard_get_event(keyboard_event_t *event);

void keyboard_init(void);
bool keyboard_has_char(void);
char keyboard_getchar(void);
void keyboard_drain(void);

#endif /* DRIVERS_KEYBOARD_H */
