#include "kernel/ready_queue.h"
#include "lib/string.h"

void ready_queue_init(ready_queue_t *rq)
{
    if (rq == NULL)
    {
        return;
    }
    memset(rq, 0, sizeof(ready_queue_t));
}

bool ready_queue_contains(const ready_queue_t *rq, const pcb_t *proc)
{
    if (rq == NULL || proc == NULL)
    {
        return false;
    }
    for (uint32_t i = 0; i < rq->count; i++)
    {
        if (rq->items[i] == proc)
        {
            return true;
        }
    }
    return false;
}

bool ready_queue_enqueue(ready_queue_t *rq, pcb_t *proc)
{
    if (rq == NULL || proc == NULL)
    {
        return false;
    }
    if (proc->state != PROC_READY)
    {
        return false;
    }
    if (ready_queue_contains(rq, proc))
    {
        return false;
    }
    if (rq->count >= READY_QUEUE_CAPACITY)
    {
        return false;
    }
    rq->items[rq->count++] = proc;
    return true;
}

pcb_t *ready_queue_dequeue(ready_queue_t *rq)
{
    if (rq == NULL || rq->count == 0U)
    {
        return NULL;
    }
    pcb_t *front = rq->items[0];
    for (uint32_t i = 0; i + 1U < rq->count; i++)
    {
        rq->items[i] = rq->items[i + 1U];
    }
    rq->count--;
    rq->items[rq->count] = NULL;
    return front;
}

bool ready_queue_remove(ready_queue_t *rq, pcb_t *proc)
{
    if (rq == NULL || proc == NULL)
    {
        return false;
    }
    for (uint32_t i = 0; i < rq->count; i++)
    {
        if (rq->items[i] == proc)
        {
            for (uint32_t j = i; j + 1U < rq->count; j++)
            {
                rq->items[j] = rq->items[j + 1U];
            }
            rq->count--;
            rq->items[rq->count] = NULL;
            return true;
        }
    }
    return false;
}

bool ready_queue_is_empty(const ready_queue_t *rq)
{
    return (rq == NULL || rq->count == 0U);
}

uint32_t ready_queue_size(const ready_queue_t *rq)
{
    return (rq != NULL) ? rq->count : 0U;
}

pcb_t *ready_queue_get_at(const ready_queue_t *rq, uint32_t index)
{
    if (rq == NULL || index >= rq->count)
    {
        return NULL;
    }
    return rq->items[index];
}
