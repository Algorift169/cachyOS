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
    console_write("NAME     ID   AT   BT   CT   TAT  WT   RT\n");
    console_write("-----------------------------------------------------\n");

    uint32_t comp = 0U;
    uint32_t sum_tat = 0U;
    uint32_t sum_wt = 0U;
    uint32_t sum_rt = 0U;

    for (uint32_t i = 0; i < count; i++) {
        const scd_sim_proc_t *p = &procs[i];
        char sname[9];
        strncpy(sname, p->name, 8U);
        sname[8] = '\0';

        if (p->completed) {
            console_printf("%-8s %-4u %-4u %-4u %-4u %-4u %-4u %-4u\n",
                           sname, p->id, p->at, p->bt,
                           p->ct, p->tat, p->wt, p->rt);
            sum_tat += p->tat;
            sum_wt += p->wt;
            sum_rt += p->rt;
            comp++;
        } else if (p->started) {
            console_printf("%-8s %-4u %-4u %-4u -    -    -    %-4u\n",
                           sname, p->id, p->at, p->bt, p->rt);
        } else {
            console_printf("%-8s %-4u %-4u %-4u -    -    -    -\n",
                           sname, p->id, p->at, p->bt);
        }
    }

    console_write("-----------------------------------------------------\n");
    console_printf("AVERAGE STATISTICS (n=%u completed)\n", comp);
    console_write("Average TAT : "); print_fixed2(sum_tat, comp); console_write("\n");
    console_write("Average WT  : "); print_fixed2(sum_wt, comp); console_write("\n");
    console_write("Average RT  : "); print_fixed2(sum_rt, comp); console_write("\n");

    if (gantt != NULL && gantt_count > 0U) {
        console_write("\nGANTT CHART\n");
        uint32_t shown = (gantt_count > 8U) ? 8U : gantt_count;
        for (uint32_t i = 0; i < shown; i++) {
            console_printf("| %s ", gantt[i].is_idle ? "IDLE" : gantt[i].name);
        }
        console_write("|\n");
        for (uint32_t i = 0; i < shown; i++) {
            console_printf("%-7u", gantt[i].start);
        }
        console_printf("%u\n", gantt[shown - 1U].end);
    }
    console_write("=====================================================\n");
}
