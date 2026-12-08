#include "cmd/commands/scd/scd.h"
#include "console/console.h"
#include "lib/string.h"

static bool parse_uint32(const char *s, uint32_t *out)
{
    if (s == NULL || *s == '\0')
    {
        return false;
    }
    uint32_t val = 0U;
    for (size_t i = 0; s[i] != '\0'; i++)
    {
        if (s[i] < '0' || s[i] > '9')
        {
            return false;
        }
        val = val * 10U + (uint32_t)(s[i] - '0');
    }
    *out = val;
    return true;
}

static bool parse_algo(const char *s, scd_algo_t *out)
{
    if (s == NULL)
    {
        return false;
    }
    if (strcmp(s, "fcfs") == 0)
    {
        *out = SCD_ALGO_FCFS;
        return true;
    }
    if (strcmp(s, "sjf") == 0)
    {
        *out = SCD_ALGO_SJF;
        return true;
    }
    if (strcmp(s, "srtf") == 0)
    {
        *out = SCD_ALGO_SRTF;
        return true;
    }
    if (strcmp(s, "rr") == 0)
    {
        *out = SCD_ALGO_RR;
        return true;
    }
    if (strcmp(s, "priority") == 0)
    {
        *out = SCD_ALGO_PRIORITY;
        return true;
    }
    if (strcmp(s, "priority-p") == 0)
    {
        *out = SCD_ALGO_PRIORITY_P;
        return true;
    }
    if (strcmp(s, "aging") == 0)
    {
        *out = SCD_ALGO_AGING;
        return true;
    }
    return false;
}

const char *scd_algo_name(scd_algo_t algo)
{
    switch (algo)
    {
    case SCD_ALGO_FCFS:
        return "FCFS";
    case SCD_ALGO_SJF:
        return "SJF";
    case SCD_ALGO_SRTF:
        return "SRTF";
    case SCD_ALGO_RR:
        return "Round Robin";
    case SCD_ALGO_PRIORITY:
        return "Priority (NP)";
    case SCD_ALGO_PRIORITY_P:
        return "Priority (P)";
    case SCD_ALGO_AGING:
        return "Priority + Aging";
    default:
        return "Unknown";
    }
}

static bool algo_uses_priority(scd_algo_t a)
{
    return a == SCD_ALGO_PRIORITY || a == SCD_ALGO_PRIORITY_P || a == SCD_ALGO_AGING;
}

bool scd_parse_args(int argc, char *argv[], scd_request_t *req)
{
    if (req == NULL || argc < 2)
    {
        return false;
    }
    memset(req, 0, sizeof(*req));

    if (strcmp(argv[1], "help") == 0)
    {
        req->mode = SCD_MODE_HELP;
        return true;
    }
    if (strcmp(argv[1], "list") == 0)
    {
        req->mode = SCD_MODE_LIST;
        return true;
    }
    if (strcmp(argv[1], "status") == 0)
    {
        req->mode = SCD_MODE_STATUS;
        return true;
    }

    if (strcmp(argv[1], "live") == 0)
    {
        req->mode = SCD_MODE_LIVE;
    }
    else if (strcmp(argv[1], "sim") == 0)
    {
        req->mode = SCD_MODE_SIM;
    }
    else
    {
        console_printf("scd: unknown mode '%s'\n", argv[1]);
        return false;
    }

    if (argc < 4 || !parse_algo(argv[2], &req->algo))
    {
        console_printf("scd: invalid or missing algorithm\n");
        return false;
    }

    int opt_idx = argc;
    for (int i = 3; i < argc; i++)
    {
        if (strncmp(argv[i], "--", 2U) == 0)
        {
            opt_idx = i;
            break;
        }
    }

    if (req->mode == SCD_MODE_LIVE)
    {
        for (int i = 3; i < opt_idx; i++)
        {
            uint32_t pid = 0U;
            if (!parse_uint32(argv[i], &pid) || req->count >= SCD_MAX_PROCS)
            {
                console_printf("scd: invalid PID '%s'\n", argv[i]);
                return false;
            }
            for (uint32_t j = 0; j < req->count; j++)
            {
                if (req->pids[j] == pid)
                {
                    console_printf("scd: duplicate PID %u\n", pid);
                    return false;
                }
            }
            req->pids[req->count++] = pid;
        }
    }
    else
    {
        if ((opt_idx - 3) % 2 != 0 || opt_idx == 3)
        {
            console_printf("scd: sim requires <NAME ID> pairs\n");
            return false;
        }
        for (int i = 3; i < opt_idx; i += 2)
        {
            uint32_t id = 0U;
            if (!parse_uint32(argv[i + 1], &id) || req->count >= SCD_MAX_PROCS)
            {
                console_printf("scd: invalid ID '%s'\n", argv[i + 1]);
                return false;
            }
            for (uint32_t j = 0; j < req->count; j++)
            {
                if (req->procs[j].id == id)
                {
                    console_printf("scd: duplicate ID %u\n", id);
                    return false;
                }
            }
            scd_sim_proc_t *p = &req->procs[req->count++];
            strncpy(p->name, argv[i], sizeof(p->name) - 1U);
            p->id = id;
        }
    }

    if (req->count == 0U)
    {
        console_printf("scd: no processes specified\n");
        return false;
    }

    /* Parse trailing options */
    int i = opt_idx;
    while (i < argc)
    {
        if (strcmp(argv[i], "--quantum") == 0)
        {
            if (i + 1 >= argc || !parse_uint32(argv[i + 1], &req->quantum) || req->quantum == 0U)
            {
                console_printf("scd: --quantum requires a positive integer\n");
                return false;
            }
            req->has_quantum = true;
            i += 2;
        }
        else if (strcmp(argv[i], "--priority") == 0)
        {
            i++;
            uint32_t pcount = 0U;
            while (i < argc && strncmp(argv[i], "--", 2U) != 0)
            {
                uint32_t prio = 0U;
                if (!parse_uint32(argv[i], &prio) || pcount >= req->count)
                {
                    console_printf("scd: invalid or extra priority value\n");
                    return false;
                }
                req->procs[pcount].priority = prio;
                req->procs[pcount].base_priority = prio;
                pcount++;
                i++;
            }
            if (pcount != req->count)
            {
                console_printf("scd: priority count (%u) != process count (%u)\n", pcount,
                               req->count);
                return false;
            }
            req->has_priority = true;
        }
        else
        {
            console_printf("scd: unknown option '%s'\n", argv[i]);
            return false;
        }
    }

    if (req->algo == SCD_ALGO_RR && !req->has_quantum)
    {
        console_printf("scd: Round Robin requires --quantum <value>\n");
        return false;
    }
    if (req->algo != SCD_ALGO_RR && req->has_quantum)
    {
        console_printf("scd: --quantum is only valid for Round Robin\n");
        return false;
    }
    if (algo_uses_priority(req->algo) && !req->has_priority)
    {
        console_printf("scd: %s requires --priority <values...>\n", scd_algo_name(req->algo));
        return false;
    }
    if (!algo_uses_priority(req->algo) && req->has_priority)
    {
        console_printf("scd: --priority is not used by %s\n", scd_algo_name(req->algo));
        return false;
    }

    return true;
}
