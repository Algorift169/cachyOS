#include "cmd/shell.h"
#include "console/console.h"
#include "fs/vfs.h"
#include "kernel/service.h"
#include "lib/string.h"

bool cmd_services(int argc, char *argv[]) {
    for (int i = 1; i < argc; i++) {
        if (shell_opt_has(argv[i], "help")) {
            console_write("services - list system services\nUsage: services [--help]\nOptions:\n  --help  Show this help\n");
            return true;
        }
    }
    if (argc <= 1 || strcmp(argv[1], "list") == 0 ||
        strcmp(argv[1], "status") == 0) {
        service_t *svcs[SERVICE_MAX_COUNT];
        uint32_t count = services_list(svcs, SERVICE_MAX_COUNT);

        console_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
        console_write("SERVICE     PID   STATE    USER  EVENTS\n");
        console_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

        for (uint32_t i = 0; i < count; i++) {
            service_t *s = svcs[i];
            console_printf("%-11s %-5u %-8s root  %u\n",
                           s->name, s->pid, service_state_name(s->state),
                           (uint32_t)s->events_handled);
        }
        return true;
    }

    if (argc >= 3) {
        if (vfs_get_uid() != 0U) {
            console_printf("services: CUDO root authorization required\n");
            return false;
        }
        if (strcmp(argv[1], "start") == 0) {
            bool ok = services_start(argv[2]);
            console_printf("services: start '%s' %s\n", argv[2],
                           ok ? "OK" : "FAILED");
            return ok;
        }
        if (strcmp(argv[1], "stop") == 0) {
            bool ok = services_stop(argv[2]);
            console_printf("services: stop '%s' %s\n", argv[2],
                           ok ? "OK" : "FAILED");
            return ok;
        }
        if (strcmp(argv[1], "restart") == 0) {
            bool ok = services_restart(argv[2]);
            console_printf("services: restart '%s' %s\n", argv[2],
                           ok ? "OK" : "FAILED");
            return ok;
        }
    }

    console_write("Usage: services [list|status|start <n>|stop <n>|restart <n>]\n");
    return false;
}
