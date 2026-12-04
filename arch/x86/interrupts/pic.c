#include "arch/x86/pic.h"
#include "arch/x86/io.h"
#include "kernel/log.h"

#define PIC1_CMD  0x20
#define PIC1_DATA 0x21
#define PIC2_CMD  0xA0
#define PIC2_DATA 0xA1

#define PIC_EOI 0x20

#define ICW1_ICW4      0x01
#define ICW1_INIT      0x10
#define ICW4_8086      0x01

void pic_init(void) {
    /* Start initialization sequence in cascade mode */
    outb(PIC1_CMD, ICW1_INIT | ICW1_ICW4);
    io_wait();
    outb(PIC2_CMD, ICW1_INIT | ICW1_ICW4);
    io_wait();

    /* ICW2: Master PIC vector offset 0x20 (32), Slave PIC offset 0x28 (40) */
    outb(PIC1_DATA, 0x20);
    io_wait();
    outb(PIC2_DATA, 0x28);
    io_wait();

    /* ICW3: Tell Master PIC there is a slave at IRQ2 (0x04), Slave cascade ID 2 */
    outb(PIC1_DATA, 0x04);
    io_wait();
    outb(PIC2_DATA, 0x02);
    io_wait();

    /* ICW4: 8086/88 mode */
    outb(PIC1_DATA, ICW4_8086);
    io_wait();
    outb(PIC2_DATA, ICW4_8086);
    io_wait();

    /* Mask all IRQs initially except cascade IRQ2 on master */
    outb(PIC1_DATA, 0xFB);
    outb(PIC2_DATA, 0xFF);

    klog_ok("pic", "8259 PIC remapped (IRQ 0-15 -> IDT 0x20-0x2F)");
}

void pic_send_eoi(uint8_t irq) {
    if (irq >= 8) {
        outb(PIC2_CMD, PIC_EOI);
    }
    outb(PIC1_CMD, PIC_EOI);
}

void pic_mask_irq(uint8_t irq) {
    uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
    uint8_t bit = (irq < 8) ? irq : (uint8_t)(irq - 8);
    uint8_t mask = inb(port) | (uint8_t)(1U << bit);
    outb(port, mask);
}

void pic_unmask_irq(uint8_t irq) {
    uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
    uint8_t bit = (irq < 8) ? irq : (uint8_t)(irq - 8);
    uint8_t mask = inb(port) & (uint8_t)~(1U << bit);
    outb(port, mask);
}
