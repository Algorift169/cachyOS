#ifndef KERNEL_READY_QUEUE_H
#define KERNEL_READY_QUEUE_H

#include "kernel/process.h"
#include <stdbool.h>
#include <stdint.h>

#define READY_QUEUE_CAPACITY PROCESS_MAX_PROCS

typedef struct
{
    pcb_t *items[READY_QUEUE_CAPACITY];
    uint32_t count;
} ready_queue_t;

void ready_queue_init(ready_queue_t *rq);
bool ready_queue_enqueue(ready_queue_t *rq, pcb_t *proc);
pcb_t *ready_queue_dequeue(ready_queue_t *rq);
bool ready_queue_remove(ready_queue_t *rq, pcb_t *proc);
bool ready_queue_contains(const ready_queue_t *rq, const pcb_t *proc);
bool ready_queue_is_empty(const ready_queue_t *rq);
uint32_t ready_queue_size(const ready_queue_t *rq);
pcb_t *ready_queue_get_at(const ready_queue_t *rq, uint32_t index);

#endif /* KERNEL_READY_QUEUE_H */
