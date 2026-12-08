#include "cmd/commands/scd/scd.h"
#include "console/console.h"
#include "lib/format.h"
#include "lib/string.h"

static void print_fixed2(uint32_t sum, uint32_t count) {
    if (count == 0U) {
        console_write("N/A");
        return;
    }
    uint32_t whole = sum / count;
    uint32_t frac = ((sum % count) * 100U) / count;
    console_printf("%u.%02u", whole, frac);
}

void scd_print_results(const char *mode_str, const char *algo_str,
                       uint32_t quantum, bool show_quantum,
                       const scd_sim_proc_t *procs, uint32_t count,
                       const scd_gantt_slice_t *gantt, uint32_t gantt_count) {
    console_write("=====================================================\n");
    console_write("             CACHYOS SCHEDULER RESULTS\n");
    console_write("=====================================================\n");
    console_printf("Mode: %s\n", mode_str);
    console_printf("Algorithm: %s\n", algo_str);
    if (show_quantum) {
        console_printf("Quantum: %u\n", quantum);
    }
    console_write("\nPROCESS RESULTS\n");
    console_write("NAME     ID  AT    BT    CT    TAT   WT    RT\n");
    console_write("-----------------------------------------------------\n");

    uint32_t comp = 0U;
    uint32_t stat_count = 0U;
    uint32_t sum_tat = 0U;
    uint32_t sum_wt = 0U;
    uint32_t sum_rt = 0U;

    for (uint32_t i = 0; i < count; i++) {
        const scd_sim_proc_t *p = &procs[i];
        char sname[9];
        strncpy(sname, p->name, 8U);
        sname[8] = '\0';

        if (p->completed) {
            console_printf("%-8s %-3u %-5u %-5u %-5u %-5u %-5u %-4u\n",
                           sname, p->id, p->at, p->bt,
                           p->ct, p->tat, p->wt, p->rt);
            sum_tat += p->tat;
            sum_wt += p->wt;
            sum_rt += p->rt;
            comp++;
            stat_count++;
        } else if (p->started) {
            if (p->tat > 0U || p->wt > 0U) {
                console_printf("%-8s %-3u %-5u %-5u %-5s %-5u %-5u %-4u\n",
                               sname, p->id, p->at, p->bt,
                               "-", p->tat, p->wt, p->rt);
                sum_tat += p->tat;
                sum_wt += p->wt;
                sum_rt += p->rt;
                stat_count++;
            } else {
                console_printf("%-8s %-3u %-5u %-5u %-5s %-5s %-5s %-4u\n",
                               sname, p->id, p->at, p->bt,
                               "-", "-", "-", p->rt);
            }
        } else {
            console_printf("%-8s %-3u %-5u %-5u %-5s %-5s %-5s %-4s\n",
                           sname, p->id, p->at, p->bt,
                           "-", "-", "-", "-");
        }
    }

    console_write("-----------------------------------------------------\n");
    if (comp > 0U || stat_count == 0U) {
        console_printf("AVERAGE STATISTICS (n=%u completed)\n", comp);
    } else {
        console_printf("AVERAGE STATISTICS (n=%u active)\n", stat_count);
    }
    console_write("Average TAT : "); print_fixed2(sum_tat, stat_count); console_write("\n");
    console_write("Average WT  : "); print_fixed2(sum_wt, stat_count); console_write("\n");
    console_write("Average RT  : "); print_fixed2(sum_rt, stat_count); console_write("\n");

    if (gantt != NULL && gantt_count > 0U) {
        console_write("\nGANTT CHART\n");
        uint32_t shown = (gantt_count > 8U) ? 8U : gantt_count;
        uint32_t idx = 0U;
        while (idx < shown) {
            uint32_t row_end = idx;
            uint32_t row_w = 1U; /* trailing '|' */
            while (row_end < shown) {
                const char *lbl = gantt[row_end].is_idle
                                      ? "IDLE"
                                      : gantt[row_end].name;
                uint32_t cell_w = (uint32_t)strlen(lbl) + 3U;
                if (row_end > idx && row_w + cell_w + 5U > 52U) {
                    break;
                }
                row_w += cell_w;
                row_end++;
            }

            for (uint32_t i = idx; i < row_end; i++) {
                console_printf("| %s ", gantt[i].is_idle ? "IDLE" : gantt[i].name);
            }
            console_write("|\n");

            for (uint32_t i = idx; i < row_end; i++) {
                const char *lbl = gantt[i].is_idle ? "IDLE" : gantt[i].name;
                uint32_t cell_w = (uint32_t)strlen(lbl) + 3U;
                char num[16];
                snprintf(num, sizeof(num), "%u", gantt[i].start);
                uint32_t nlen = (uint32_t)strlen(num);
                console_write(num);
                for (uint32_t sp = nlen; sp < cell_w; sp++) {
                    console_write(" ");
                }
            }
            console_printf("%u\n", gantt[row_end - 1U].end);
            idx = row_end;
        }
    }
    console_write("=====================================================\n");
}
