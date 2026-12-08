#include "fs/vfs.h"
#include "kernel/log.h"
#include "kernel/process.h"
#include "kernel/rootfs.h"
#include "kernel/service.h"
#include "lib/format.h"
#include "lib/string.h"

static service_t service_table[SERVICE_MAX_COUNT];
static uint32_t service_count = 0U;

static const char *const SVC_DIRS[] = {
    "/system/config/services",   "/system/services/blackhole",      "/system/services/io",
    "/system/services/logging",  "/system/services/device-manager", "/system/services/storage",
    "/system/services/memory",   "/system/services/console",        "/system/services/recovery",
    "/system/services/security", "/system/services/network",
};

const char *service_state_name(service_state_t st)
{
    switch (st)
    {
    case SVC_STOPPED:
        return "STOPPED";
    case SVC_STARTING:
        return "STARTING";
    case SVC_RUNNING:
        return "RUNNING";
    case SVC_BLOCKED:
        return "BLOCKED";
    case SVC_STOPPING:
        return "STOPPING";
    case SVC_FAILED:
        return "FAILED";
    default:
        return "UNKNOWN";
    }
}

void services_init(void)
{
    memset(service_table, 0, sizeof(service_table));
    service_count = 0U;

    for (uint32_t i = 0; i < (uint32_t)(sizeof(SVC_DIRS) / sizeof(SVC_DIRS[0])); i++)
    {
        vfs_stat_t st;
        if (!vfs_stat(SVC_DIRS[i], &st))
        {
            (void)vfs_mkdir(SVC_DIRS[i]);
        }
    }
}

service_t *services_find(const char *name)
{
    if (name == NULL)
    {
        return NULL;
    }
    for (uint32_t i = 0; i < service_count; i++)
    {
        if (strcmp(service_table[i].name, name) == 0 ||
            strcmp(service_table[i].proc_name, name) == 0)
        {
            return &service_table[i];
        }
    }
    return NULL;
}

static void write_default_svc_conf(const service_t *svc)
{
    char path[96];
    snprintf(path, sizeof(path), "/system/config/services/%s.conf", svc->name);
    vfs_stat_t st;
    if (vfs_stat(path, &st))
    {
        return;
    }
    int fd = vfs_open(path, VFS_O_WRONLY | VFS_O_CREAT);
    if (fd < 0)
    {
        return;
    }
    char buf[160];
    int n = snprintf(buf, sizeof(buf), "enabled=%s\npriority=%u\nrestart=%s\ndep=%s\n",
                     svc->enabled ? "true" : "false", svc->priority,
                     svc->restart_on_fail ? "always" : "never",
                     svc->dep_name != NULL ? svc->dep_name : "none");
    if (n > 0)
    {
        (void)vfs_write(fd, buf, (uint32_t)n);
    }
    vfs_close(fd);
}

bool services_register(const char *name, const char *proc_name, const char *desc, uint32_t priority,
                       proc_entry_t entry, const char *dep_name, bool enabled, bool restart_on_fail)
{
    if (name == NULL || proc_name == NULL || service_count >= SERVICE_MAX_COUNT)
    {
        return false;
    }
    if (services_find(name) != NULL)
    {
        return false;
    }

    service_t *s = &service_table[service_count++];
    memset(s, 0, sizeof(*s));
    strncpy(s->name, name, SERVICE_NAME_MAX - 1U);
    strncpy(s->proc_name, proc_name, PROCESS_NAME_MAX - 1U);
    if (desc != NULL)
    {
        strncpy(s->description, desc, sizeof(s->description) - 1U);
    }
    s->uid = 0U;
    s->gid = 0U;
    s->ring = 0U;
    s->priority = priority;
    s->state = SVC_STOPPED;
    s->enabled = enabled;
    s->restart_on_fail = restart_on_fail;
    s->entry = entry;
    s->dep_name = dep_name;

    write_default_svc_conf(s);
    return true;
}

bool services_start(const char *name)
{
    service_t *s = services_find(name);
    if (s == NULL || !s->enabled || s->entry == NULL)
    {
        return false;
    }
    if (s->state == SVC_RUNNING || s->state == SVC_BLOCKED)
    {
        return true;
    }
    if (s->dep_name != NULL)
    {
        service_t *dep = services_find(s->dep_name);
        if (dep == NULL || (dep->state != SVC_RUNNING && dep->state != SVC_BLOCKED))
        {
            klog_warn("svc", "Cannot start '%s': dependency '%s' not ready", s->name, s->dep_name);
            s->state = SVC_FAILED;
            return false;
        }
    }

    s->state = SVC_STARTING;
    int32_t pid = process_create(s->proc_name, s->entry, s, s->priority, 10U);
    if (pid <= 0)
    {
        s->state = SVC_FAILED;
        return false;
    }
    s->pid = (uint32_t)pid;
    s->state = SVC_RUNNING;

    char msg[96];
    snprintf(msg, sizeof(msg), "Service '%s' started (PID=%u)", s->name, s->pid);
    rootfs_append_log("/system/logs/system.log", msg);
    return true;
}

bool services_stop(const char *name)
{
    service_t *s = services_find(name);
    if (s == NULL || s->pid == 0U)
    {
        return false;
    }
    s->state = SVC_STOPPING;
    (void)process_terminate(s->pid, 0);
    s->pid = 0U;
    s->state = SVC_STOPPED;
    return true;
}

bool services_restart(const char *name)
{
    service_t *s = services_find(name);
    if (s == NULL)
    {
        return false;
    }
    if (s->pid != 0U)
    {
        (void)services_stop(name);
    }
    s->restarts++;
    return services_start(name);
}

uint32_t services_list(service_t *out[], uint32_t max_count)
{
    if (out == NULL || max_count == 0U)
    {
        return 0U;
    }
    uint32_t n = 0U;
    for (uint32_t i = 0; i < service_count && n < max_count; i++)
    {
        out[n++] = &service_table[i];
    }
    return n;
}

void services_supervise(void)
{
    for (uint32_t i = 0; i < service_count; i++)
    {
        service_t *s = &service_table[i];
        if ((s->state == SVC_RUNNING || s->state == SVC_BLOCKED) && s->pid != 0U)
        {
            pcb_t *p = process_get_by_pid(s->pid);
            if (p == NULL || p->state == PROC_TERMINATED)
            {
                s->state = SVC_FAILED;
                s->pid = 0U;
                if (s->restart_on_fail)
                {
                    (void)services_restart(s->name);
                }
            }
        }
    }
}
