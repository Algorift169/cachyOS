#include "arch/x86/io.h"
#include "cmd/commands/scd/scd.h"
#include "cmd/signal.h"
#include "console/console.h"
#include "drivers/keyboard.h"
#include "lib/string.h"

static bool read_uint_interactive(const char *prompt, uint32_t *out)
{
    char buf[16];
    size_t len = 0U;
    console_write(prompt);
    for (;;)
    {
        if (shell_signal_interrupted())
        {
            return false;
        }
        while (!keyboard_has_char())
        {
            if (shell_signal_interrupted())
            {
                return false;
            }
            cpu_hlt();
        }
        char c = keyboard_getchar();
        if (c == '\n' || c == '\r')
        {
            if (len > 0U)
            {
                console_write("\n");
                buf[len] = '\0';
                uint32_t val = 0U;
                for (size_t i = 0; i < len; i++)
                {
                    val = val * 10U + (uint32_t)(buf[i] - '0');
                }
                *out = val;
                return true;
            }
        }
        else if (c == '\b' && len > 0U)
        {
            len--;
            console_write("\b");
        }
        else if (c >= '0' && c <= '9' && len + 1U < sizeof(buf))
        {
            buf[len++] = c;
            char s[2] = {c, '\0'};
            console_write(s);
        }
    }
}

static void record_gantt(scd_gantt_slice_t *gantt, uint32_t *gcount, const char *name, uint32_t t,
                         bool is_idle)
{
    if (*gcount > 0U)
    {
        scd_gantt_slice_t *last = &gantt[*gcount - 1U];
        if (last->is_idle == is_idle && last->end == t &&
            (is_idle || strcmp(last->name, name) == 0))
        {
            last->end = t + 1U;
            return;
        }
    }
    if (*gcount < SCD_MAX_GANTT)
    {
        scd_gantt_slice_t *s = &gantt[(*gcount)++];
        strncpy(s->name, is_idle ? "IDLE" : name, sizeof(s->name) - 1U);
        s->name[sizeof(s->name) - 1U] = '\0';
        s->start = t;
        s->end = t + 1U;
        s->is_idle = is_idle;
    }
}

bool scd_run_simulation(scd_request_t *req, bool interactive)
{
    if (req == NULL || req->count == 0U)
    {
        return false;
    }

    if (interactive)
    {
        console_write("\nPROCESS CONFIGURATION\n");
        console_write("Enter AT and BT for each process:\n");
        for (uint32_t i = 0; i < req->count; i++)
        {
            console_printf("Process %s (ID=%u):\n", req->procs[i].name, req->procs[i].id);
            if (!read_uint_interactive("  AT: ", &req->procs[i].at) ||
                !read_uint_interactive("  BT: ", &req->procs[i].bt))
            {
                return false;
            }
        }
    }

    uint32_t completed = 0U;
    for (uint32_t i = 0; i < req->count; i++)
    {
        req->procs[i].rem = req->procs[i].bt;
        req->procs[i].started = false;
        req->procs[i].completed = (req->procs[i].bt == 0U);
        req->procs[i].age_counter = 0U;
        req->procs[i].priority = req->procs[i].base_priority;
        if (req->procs[i].bt == 0U)
        {
            req->procs[i].ct = req->procs[i].at;
            req->procs[i].tat = 0U;
            req->procs[i].wt = 0U;
            req->procs[i].rt = 0U;
            completed++;
        }
    }

    scd_gantt_slice_t gantt[SCD_MAX_GANTT];
    uint32_t gcount = 0U;

    /* Round Robin ready queue (indices into req->procs) */
    uint32_t rr_q[SCD_MAX_PROCS * 4U];
    uint32_t rr_head = 0U, rr_tail = 0U;
    bool in_rr[SCD_MAX_PROCS];
    memset(in_rr, 0, sizeof(in_rr));

    uint32_t t = 0U;
    int32_t current = -1;
    uint32_t q_rem = 0U;

    while (completed < req->count && t < 10000U)
    {
        if (req->algo == SCD_ALGO_RR)
        {
            for (uint32_t i = 0; i < req->count; i++)
            {
                if (!req->procs[i].completed && !in_rr[i] && req->procs[i].at <= t)
                {
                    rr_q[rr_tail % (SCD_MAX_PROCS * 4U)] = i;
                    rr_tail++;
                    in_rr[i] = true;
                }
            }
        }

        /* Select next process */
        int32_t next = current;
        if (req->algo == SCD_ALGO_RR)
        {
            if (current >= 0 && (req->procs[current].completed || q_rem == 0U))
            {
                if (!req->procs[current].completed)
                {
                    rr_q[rr_tail % (SCD_MAX_PROCS * 4U)] = (uint32_t)current;
                    rr_tail++;
                }
                current = -1;
            }
            if (current < 0 && rr_head < rr_tail)
            {
                current = (int32_t)rr_q[rr_head % (SCD_MAX_PROCS * 4U)];
                rr_head++;
                q_rem = req->quantum;
            }
            next = current;
        }
        else
        {
            bool preemptive = (req->algo == SCD_ALGO_SRTF || req->algo == SCD_ALGO_PRIORITY_P ||
                               req->algo == SCD_ALGO_AGING);
            if (current >= 0 && req->procs[current].completed)
            {
                current = -1;
            }
            if (current < 0 || preemptive)
            {
                int32_t best = -1;
                for (uint32_t i = 0; i < req->count; i++)
                {
                    scd_sim_proc_t *p = &req->procs[i];
                    if (p->completed || p->at > t)
                    {
                        continue;
                    }
                    if (best < 0)
                    {
                        best = (int32_t)i;
                        continue;
                    }
                    scd_sim_proc_t *b = &req->procs[best];
                    if (req->algo == SCD_ALGO_FCFS)
                    {
                        if (p->at < b->at)
                            best = (int32_t)i;
                    }
                    else if (req->algo == SCD_ALGO_SJF || req->algo == SCD_ALGO_SRTF)
                    {
                        if (p->rem < b->rem || (p->rem == b->rem && p->at < b->at))
                            best = (int32_t)i;
                    }
                    else
                    {
                        if (p->priority < b->priority ||
                            (p->priority == b->priority && p->at < b->at))
                            best = (int32_t)i;
                    }
                }
                next = best;
            }
        }

        if (next < 0)
        {
            record_gantt(gantt, &gcount, "IDLE", t, true);
            t++;
            continue;
        }

        current = next;
        scd_sim_proc_t *cur = &req->procs[current];
        if (!cur->started)
        {
            cur->started = true;
            cur->first_exec = t;
            cur->rt = t - cur->at;
        }

        record_gantt(gantt, &gcount, cur->name, t, false);
        cur->rem--;
        if (req->algo == SCD_ALGO_RR && q_rem > 0U)
        {
            q_rem--;
        }

        /* Aging for waiting ready processes */
        if (req->algo == SCD_ALGO_AGING)
        {
            for (uint32_t i = 0; i < req->count; i++)
            {
                if ((int32_t)i != current && !req->procs[i].completed && req->procs[i].at <= t)
                {
                    req->procs[i].age_counter++;
                    if (req->procs[i].age_counter >= SCD_AGING_INTERVAL &&
                        req->procs[i].priority > 0U)
                    {
                        req->procs[i].priority--;
                        req->procs[i].age_counter = 0U;
                    }
                }
            }
        }

        t++;
        if (cur->rem == 0U)
        {
            cur->completed = true;
            cur->ct = t;
            cur->tat = cur->ct - cur->at;
            cur->wt = cur->tat - cur->bt;
            completed++;
            current = -1;
        }
    }

    scd_print_results("SIMULATION", scd_algo_name(req->algo), req->quantum,
                      req->algo == SCD_ALGO_RR, req->procs, req->count, gantt, gcount);
    return true;
}
