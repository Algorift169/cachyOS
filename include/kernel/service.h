#ifndef KERNEL_SERVICE_H
#define KERNEL_SERVICE_H

#include "kernel/process.h"
#include <stdbool.h>
#include <stdint.h>

#define SERVICE_MAX_COUNT 16U
#define SERVICE_NAME_MAX  24U

typedef enum {
    SVC_STOPPED = 0,
    SVC_STARTING = 1,
    SVC_RUNNING = 2,
    SVC_BLOCKED = 3,
    SVC_STOPPING = 4,
    SVC_FAILED = 5,
} service_state_t;

typedef struct {
    char name[SERVICE_NAME_MAX];
    char proc_name[PROCESS_NAME_MAX];
    char description[48];
    uint32_t pid;
    uint32_t uid;
    uint32_t gid;
    uint8_t ring;
    uint32_t priority;
    service_state_t state;
    bool enabled;
    bool restart_on_fail;
    uint32_t restarts;
    uint64_t events_handled;
    proc_entry_t entry;
    const char *dep_name;
} service_t;

typedef struct {
    uint64_t discard_ops;
    uint64_t discard_bytes;
    bool interface_ok;
} blackhole_stats_t;

typedef struct {
    uint64_t io_requests;
    uint64_t io_errors;
    uint64_t kbd_events;
} io_stats_t;

void services_init(void);
bool services_register(const char *name, const char *proc_name,
                       const char *desc, uint32_t priority,
                       proc_entry_t entry, const char *dep_name,
                       bool enabled, bool restart_on_fail);
bool services_start(const char *name);
bool services_stop(const char *name);
bool services_restart(const char *name);
void services_start_all(void);
void services_supervise(void);

service_t *services_find(const char *name);
uint32_t services_list(service_t *out[], uint32_t max_count);
const char *service_state_name(service_state_t st);

void blackhole_service_record(uint32_t bytes);
blackhole_stats_t blackhole_service_get_stats(void);
void iod_record_io(bool is_error);
void iod_record_kbd(void);
io_stats_t iod_get_stats(void);
bool netd_is_available(void);

#endif /* KERNEL_SERVICE_H */
