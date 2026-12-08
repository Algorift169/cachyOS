#include "cmd/commands/pg/pg.h"
#include "console/console.h"
#include "lib/string.h"
#include "mm/pmm.h"

bool pg_cmd_frames(int argc, char *argv[]) {
    bool verbose = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            console_write("Usage: pg frames [--verbose] [--help]\n");
            console_write("Display physical memory and frame allocator statistics.\n");
            return true;
        } else if (strcmp(argv[i], "--verbose") == 0 ||
                   strcmp(argv[i], "-v") == 0) {
            verbose = true;
        } else {
            console_printf("pg frames: unknown option '%s'\n", argv[i]);
            return false;
        }
    }

    pmm_stats_t s;
    pmm_get_stats(&s);

    console_write("\nPHYSICAL FRAME STATISTICS\n\n");
    console_printf("Frame Size          : %u bytes\n", s.frame_size);
    console_printf("Total RAM           : %llu MiB (%llu bytes)\n",
                   (unsigned long long)(s.total_memory_bytes / (1024ULL * 1024ULL)),
                   (unsigned long long)s.total_memory_bytes);
    console_printf("Free Memory         : %llu MiB (%llu bytes)\n",
                   (unsigned long long)(s.free_memory_bytes / (1024ULL * 1024ULL)),
                   (unsigned long long)s.free_memory_bytes);
    console_printf("Total Frames        : %u\n", s.total_frames);
    console_printf("Used Frames         : %u\n", s.used_frames);
    console_printf("Free Frames         : %u\n\n", s.free_frames);
    console_printf("Allocation Count    : %llu\n",
                   (unsigned long long)s.alloc_count);
    console_printf("Release Count       : %llu\n",
                   (unsigned long long)s.free_count);

    if (verbose) {
        console_printf("Highest Frame Index : %u\n", s.highest_frame);
        console_printf("Max Phys Address    : 0x%08x\n",
                       pmm_get_max_phys_addr());
    }
    return true;
}
