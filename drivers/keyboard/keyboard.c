#include "drivers/keyboard.h"
#include "arch/x86/io.h"
#include "arch/x86/isr.h"
#include "arch/x86/pic.h"
#include "kernel/log.h"
#include <stdint.h>

#define KBD_DATA_PORT   0x60
#define KBD_STATUS_PORT 0x64
#define KBD_BUF_SIZE    128

static volatile char kbd_buf[KBD_BUF_SIZE];
static volatile uint32_t kbd_head = 0;
static volatile uint32_t kbd_tail = 0;
static bool shift_pressed = false;
static bool caps_lock = false;

static const char scancode_normal[128] = {
    0,    27,  '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0,    'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    0,    '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,
    '*',  0,   ' ', 0
};

static const char scancode_shift[128] = {
    0,    27,  '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
    '\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n',
    0,    'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~',
    0,    '|', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0,
    '*',  0,   ' ', 0
};

static void kbd_push_char(char c) {
    uint32_t next = (kbd_head + 1U) % KBD_BUF_SIZE;
    if (next != kbd_tail) {
        kbd_buf[kbd_head] = c;
        kbd_head = next;
    }
}

static void keyboard_irq_handler(registers_t *regs) {
    (void)regs;
    uint8_t sc = inb(KBD_DATA_PORT);

    if (sc == 0x2A || sc == 0x36) {
        shift_pressed = true;
        return;
    }
    if (sc == 0xAA || sc == 0xB6) {
        shift_pressed = false;
        return;
    }
    if (sc == 0x3A) {
        caps_lock = !caps_lock;
        return;
    }

    /* Ignore key releases (bit 7 set) and extended prefix */
    if (sc & 0x80U) {
        return;
    }

    char c = shift_pressed ? scancode_shift[sc] : scancode_normal[sc];
    if (c == 0) {
        return;
    }

    if (caps_lock && !shift_pressed && c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    } else if (caps_lock && shift_pressed && c >= 'A' && c <= 'Z') {
        c = (char)(c - 'A' + 'a');
    }

    kbd_push_char(c);
}

void keyboard_init(void) {
    /* Drain any pending scancode in controller buffer */
    while (inb(KBD_STATUS_PORT) & 0x01U) {
        (void)inb(KBD_DATA_PORT);
    }
    isr_register_handler(IRQ1, keyboard_irq_handler);
    pic_unmask_irq(1);
    klog_ok("kbd", "PS/2 keyboard driver initialized (IRQ1)");
}

bool keyboard_has_char(void) {
    return kbd_head != kbd_tail;
}

char keyboard_getchar(void) {
    uint32_t flags = cpu_irq_save();
    if (kbd_head == kbd_tail) {
        cpu_irq_restore(flags);
        return 0;
    }
    char c = kbd_buf[kbd_tail];
    kbd_tail = (kbd_tail + 1U) % KBD_BUF_SIZE;
    cpu_irq_restore(flags);
    return c;
}
