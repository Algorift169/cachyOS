#ifndef DRIVERS_TIMER_H
#define DRIVERS_TIMER_H

#include <stdbool.h>
#include <stdint.h>

#define PIT_BASE_FREQ_HZ 1193182U
#define TIMER_DEFAULT_HZ 1000U // timer frequency in Hz (ticks per second)

typedef void (*timer_callback_t)(uint64_t ticks);

void timer_init(uint32_t frequency_hz);
uint64_t timer_get_ticks(void);
uint64_t timer_get_uptime_ms(void);
uint32_t timer_get_frequency(void);
bool timer_register_callback(timer_callback_t cb);
void timer_sleep_ms(uint32_t ms);

#endif /* DRIVERS_TIMER_H */
