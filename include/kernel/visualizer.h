#ifndef KERNEL_VISUALIZER_H
#define KERNEL_VISUALIZER_H

#include <stdint.h>

void visualizer_render_dashboard(void);
void visualizer_render_process_table(uint8_t start_row, uint8_t max_rows);
void visualizer_render_gantt_chart(uint8_t row);
void visualizer_render_stats(uint8_t start_row);

#endif /* KERNEL_VISUALIZER_H */
