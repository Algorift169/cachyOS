#include "cmd/timeout.h"
#include "arch/x86/io.h"
#include "cmd/signal.h"
#include "drivers/timer.h"
#include "lib/string.h"

static bool timeout_active;
static bool timeout_expired;
static uint64_t timeout_deadline_ms;
static bool timeout_callback_registered;

static bool parse_seconds(const char *text, uint32_t *out)
{
    if (text == NULL || text[0] == '\0' || out == NULL)
    {
        return false;
    }

    uint32_t value = 0U;
    for (size_t i = 0U; text[i] != '\0'; i++)
    {
        if (text[i] < '0' || text[i] > '9')
        {
            return false;
        }
        uint32_t digit = (uint32_t)(text[i] - '0');
        if (value > (0xFFFFFFFFU - digit) / 10U)
        {
            return false;
        }
        value = value * 10U + digit;
    }

    if (value == 0U)
    {
        return false;
    }
    *out = value;
    return true;
}

static void timeout_tick(uint64_t ticks)
{
    (void)ticks;
    if (!timeout_active || timeout_expired)
    {
        return;
    }
    if (timer_get_uptime_ms() >= timeout_deadline_ms)
    {
        timeout_expired = true;
        shell_signal_raise_int();
    }
}

bool shell_timeout_extract(int *argc, char *argv[], uint32_t *seconds)
{
    if (argc == NULL || argv == NULL || seconds == NULL)
    {
        return false;
    }

    *seconds = 0U;
    bool present = false;
    bool valid = true;
    int write = 0;

    for (int read = 0; read < *argc; read++)
    {
        const char *arg = argv[read];
        if (arg == NULL)
        {
            continue;
        }

        if (strcmp(arg, "--timeout") == 0)
        {
            present = true;
            if (read + 1 >= *argc)
            {
                valid = false;
                continue;
            }
            if (!parse_seconds(argv[read + 1], seconds))
            {
                valid = false;
            }
            read++;
            continue;
        }

        if (strncmp(arg, "--timeout=", 10U) == 0U)
        {
            present = true;
            if (!parse_seconds(arg + 10U, seconds))
            {
                valid = false;
            }
            continue;
        }

        if (strncmp(arg, "--timeout", 9U) == 0U)
        {
            present = true;
            if (!parse_seconds(arg + 9U, seconds))
            {
                valid = false;
            }
            continue;
        }

        argv[write++] = argv[read];
    }

    for (int i = write; i < *argc; i++)
    {
        argv[i] = NULL;
    }
    *argc = write;

    if (!present)
    {
        *seconds = 0U;
    }
    return valid;
}

bool shell_timeout_start(uint32_t seconds)
{
    timeout_active = seconds > 0U;
    timeout_expired = false;
    timeout_deadline_ms = 0ULL;

    if (!timeout_active)
    {
        return true;
    }

    timeout_deadline_ms = timer_get_uptime_ms() + (uint64_t)seconds * 1000ULL;
    if (!timeout_callback_registered)
    {
        timeout_callback_registered = timer_register_callback(timeout_tick);
        if (!timeout_callback_registered)
        {
            timeout_active = false;
            return false;
        }
    }
    return true;
}

void shell_timeout_end(void)
{
    timeout_active = false;
    timeout_expired = false;
    timeout_deadline_ms = 0ULL;
}

bool shell_timeout_active(void)
{
    return timeout_active;
}

bool shell_timeout_expired(void)
{
    return timeout_expired;
}

bool shell_timeout_wait(void)
{
    if (!timeout_active)
    {
        return true;
    }
    while (!timeout_expired && !shell_signal_interrupted())
    {
        if (timer_get_uptime_ms() >= timeout_deadline_ms)
        {
            timeout_expired = true;
            shell_signal_raise_int();
            break;
        }
        cpu_hlt();
    }
    return timeout_expired;
}
