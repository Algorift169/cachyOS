#include "drivers/keyboard.h"
#include "arch/x86/io.h"
#include "arch/x86/isr.h"
#include "arch/x86/pic.h"
#include "cmd/signal.h"
#include "kernel/log.h"
#include <stddef.h>
#include <stdint.h>

#define KBD_DATA_PORT 0x60
#define KBD_STATUS_PORT 0x64
#define KBD_BUF_SIZE 128

static volatile char kbd_buf[KBD_BUF_SIZE];
static volatile uint32_t kbd_head = 0;
static volatile uint32_t kbd_tail = 0;
static bool shift_pressed = false;
static bool caps_lock = false;
static bool ctrl_pressed = false, alt_pressed = false, extended_prefix = false;
static volatile keyboard_event_t event_buf[KBD_BUF_SIZE];
static volatile uint32_t event_head = 0, event_tail = 0;

static const char scancode_normal[128] = {
    0,    27,  '1', '2', '3', '4', '5', '6', '7', '8', '9',  '0', '-', '=',  '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p',  '[', ']', '\n', 0,
    'a',  's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0,   '\\', 'z',
    'x',  'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,   '*',  0,   ' ', 0};

static const char scancode_shift[128] = {
    0,    27,  '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+',  '\b',
    '\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n', 0,
    'A',  'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~', 0,   '|',  'Z',
    'X',  'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0,   '*', 0,   ' ', 0};

static void kbd_push_char(char c)
{
    uint32_t next = (kbd_head + 1U) % KBD_BUF_SIZE;
    if (next != kbd_tail)
    {
        kbd_buf[kbd_head] = c;
        kbd_head = next;
    }
}
static void kbd_push_event(keyboard_event_t e)
{
    uint32_t next = (event_head + 1U) % KBD_BUF_SIZE;
    if (next != event_tail)
    {
        event_buf[event_head] = e;
        event_head = next;
    }
}

static void keyboard_irq_handler(registers_t *regs)
{
    (void)regs;
    uint8_t sc = inb(KBD_DATA_PORT);

    if (sc == 0xE0U)
    {
        extended_prefix = true;
        return;
    }
    bool ext = extended_prefix;
    extended_prefix = false;
    bool released = (sc & 0x80U) != 0U;
    uint8_t code = (uint8_t)(sc & 0x7FU);
    if (code == 0x1DU)
    {
        ctrl_pressed = !released;
        return;
    }
    if (!ext && (code == 0x38U))
    {
        alt_pressed = !released;
        return;
    }
    if (!ext && (code == 0x2AU || code == 0x36U))
    {
        shift_pressed = !released;
        return;
    }
    if (released)
        return;
    if (!ext && code == 0x3AU)
    {
        caps_lock = !caps_lock;
        return;
    }
    keyboard_event_t ev = {0};
    ev.pressed = true;
    ev.ctrl = ctrl_pressed;
    ev.shift = shift_pressed;
    ev.alt = alt_pressed;
    ev.extended = ext;
    if (ext)
    {
        switch (code)
        {
        case 0x48:
            ev.key = KEY_UP;
            break;
        case 0x50:
            ev.key = KEY_DOWN;
            break;
        case 0x4B:
            ev.key = KEY_LEFT;
            break;
        case 0x4D:
            ev.key = KEY_RIGHT;
            break;
        case 0x47:
            ev.key = KEY_HOME;
            break;
        case 0x4F:
            ev.key = KEY_END;
            break;
        case 0x49:
            ev.key = KEY_PAGE_UP;
            break;
        case 0x51:
            ev.key = KEY_PAGE_DOWN;
            break;
        case 0x53:
            ev.key = KEY_DELETE;
            break;
        default:
            ev.key = KEY_NONE;
            break;
        }
        kbd_push_event(ev);
        return;
    }

    if (code == 1U)
    {
        ev.key = KEY_ESCAPE;
        kbd_push_event(ev);
        return;
    }
    char c = shift_pressed ? scancode_shift[code] : scancode_normal[code];
    if (c == 0)
    {
        return;
    }

    if (caps_lock && !shift_pressed && c >= 'a' && c <= 'z')
    {
        c = (char)(c - 'a' + 'A');
    }
    else if (caps_lock && shift_pressed && c >= 'A' && c <= 'Z')
    {
        c = (char)(c - 'A' + 'a');
    }

    if (ctrl_pressed && c >= 'a' && c <= 'z')
        c = (char)(c - 'a' + 1);
    if (c == 0x03)
    {
        shell_signal_raise_int();
    }
    ev.key = KEY_CHAR;
    ev.character = c;
    kbd_push_event(ev);
    if (c >= ' ' || c == '\n' || c == '\b' || c == '\t' ||
        (c == 0x03 && !shell_signal_is_cmd_running()))
        kbd_push_char(c);
}

void keyboard_init(void)
{
    /* Drain any pending scancode in controller buffer */
    while (inb(KBD_STATUS_PORT) & 0x01U)
    {
        (void)inb(KBD_DATA_PORT);
    }
    isr_register_handler(IRQ1, keyboard_irq_handler);
    pic_unmask_irq(1);
    klog_ok("kbd", "PS/2 keyboard driver initialized (IRQ1)");
}

bool keyboard_has_char(void)
{
    return kbd_head != kbd_tail;
}
bool keyboard_get_event(keyboard_event_t *event)
{
    if (event == NULL || event_head == event_tail)
        return false;
    uint32_t flags = cpu_irq_save();
    if (event_head == event_tail)
    {
        cpu_irq_restore(flags);
        return false;
    }
    *event = event_buf[event_tail];
    event_tail = (event_tail + 1U) % KBD_BUF_SIZE;
    cpu_irq_restore(flags);
    return true;
}

void keyboard_drain(void)
{
    uint32_t flags = cpu_irq_save();
    kbd_head = 0U;
    kbd_tail = 0U;
    event_head = 0U;
    event_tail = 0U;
    cpu_irq_restore(flags);
}

char keyboard_getchar(void)
{
    uint32_t flags = cpu_irq_save();
    if (kbd_head == kbd_tail)
    {
        cpu_irq_restore(flags);
        return 0;
    }
    char c = kbd_buf[kbd_tail];
    kbd_tail = (kbd_tail + 1U) % KBD_BUF_SIZE;
    cpu_irq_restore(flags);
    return c;
}
