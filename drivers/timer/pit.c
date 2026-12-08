#include "arch/x86/io.h"
#include "arch/x86/isr.h"
#include "arch/x86/pic.h"
#include "drivers/timer.h"
#include "kernel/log.h"

#define PIT_CHANNEL0_DATA 0x40
#define PIT_COMMAND_PORT 0x43
#define PIT_CMD_CH0_RATE 0x36 /* Channel 0, lobyte/hibyte, mode 3 (square wave), binary */

#define MAX_TIMER_CALLBACKS 8

static volatile uint64_t timer_ticks = 0;
static uint32_t timer_freq_hz = TIMER_DEFAULT_HZ;
static timer_callback_t callbacks[MAX_TIMER_CALLBACKS];

static uint64_t udiv64_32(uint64_t n, uint32_t d)
{
    if (d == 0)
    {
        return 0;
    }
    uint64_t q = 0;
    uint64_t r = 0;
    for (int i = 63; i >= 0; i--)
    {
        r = (r << 1) | ((n >> i) & 1ULL);
        if (r >= d)
        {
            r -= d;
            q |= (1ULL << i);
        }
    }
    return q;
}

static void pit_irq_handler(registers_t *regs)
{
    (void)regs;
    timer_ticks++;

    /* Acknowledge IRQ0 before callbacks so timer-driven context switches
       do not leave IRQ0 masked on the PIC. */
    pic_send_eoi(0);

    for (int i = 0; i < MAX_TIMER_CALLBACKS; i++)
    {
        if (callbacks[i] != 0)
        {
            callbacks[i](timer_ticks);
        }
    }
}

void timer_init(uint32_t frequency_hz)
{
    if (frequency_hz < 19U)
    {
        frequency_hz = 19U;
    }
    else if (frequency_hz > PIT_BASE_FREQ_HZ)
    {
        frequency_hz = PIT_BASE_FREQ_HZ;
    }

    uint32_t divisor = PIT_BASE_FREQ_HZ / frequency_hz;
    if (divisor == 0U)
    {
        divisor = 1U;
    }
    if (divisor > 65535U)
    {
        divisor = 65535U;
    }

    timer_freq_hz = PIT_BASE_FREQ_HZ / divisor;
    timer_ticks = 0;

    isr_register_handler(IRQ0, pit_irq_handler);

    outb(PIT_COMMAND_PORT, PIT_CMD_CH0_RATE);
    outb(PIT_CHANNEL0_DATA, (uint8_t)(divisor & 0xFFU));
    outb(PIT_CHANNEL0_DATA, (uint8_t)((divisor >> 8) & 0xFFU));

    pic_unmask_irq(0);
    klog_ok("timer", "PIT initialized @ %u Hz (divisor=%u)", timer_freq_hz, divisor);
}

uint64_t timer_get_ticks(void)
{
    uint32_t flags = cpu_irq_save();
    uint64_t t = timer_ticks;
    cpu_irq_restore(flags);
    return t;
}

uint64_t timer_get_uptime_ms(void)
{
    uint64_t ticks = timer_get_ticks();
    return udiv64_32(ticks * 1000ULL, timer_freq_hz);
}

uint32_t timer_get_frequency(void)
{
    return timer_freq_hz;
}

bool timer_register_callback(timer_callback_t cb)
{
    if (cb == 0)
    {
        return false;
    }
    uint32_t flags = cpu_irq_save();
    for (int i = 0; i < MAX_TIMER_CALLBACKS; i++)
    {
        if (callbacks[i] == 0)
        {
            callbacks[i] = cb;
            cpu_irq_restore(flags);
            return true;
        }
    }
    cpu_irq_restore(flags);
    return false;
}

void timer_sleep_ms(uint32_t ms)
{
    uint64_t target = timer_get_uptime_ms() + (uint64_t)ms;
    while (timer_get_uptime_ms() < target)
    {
        cpu_hlt();
    }
}
