#include "cmd/signal.h"

static volatile bool g_cmd_running = false;
static volatile bool g_sigint_pending = false;

void shell_signal_begin_cmd(void)
{
    g_sigint_pending = false;
    g_cmd_running = true;
}

void shell_signal_end_cmd(void)
{
    g_cmd_running = false;
    g_sigint_pending = false;
}

void shell_signal_raise_int(void)
{
    if (g_cmd_running)
    {
        g_sigint_pending = true;
    }
}

bool shell_signal_is_cmd_running(void)
{
    return g_cmd_running;
}

bool shell_signal_interrupted(void)
{
    return g_sigint_pending;
}

void shell_signal_clear(void)
{
    g_sigint_pending = false;
}
