#ifndef CMD_PG_H
#define CMD_PG_H

#include <stdbool.h>

bool cmd_pg(int argc, char *argv[]);

bool pg_cmd_status(int argc, char *argv[]);
bool pg_cmd_stats(int argc, char *argv[]);
bool pg_cmd_map(int argc, char *argv[]);
bool pg_cmd_walk(int argc, char *argv[]);
bool pg_cmd_tables(int argc, char *argv[]);
bool pg_cmd_faults(int argc, char *argv[]);
bool pg_cmd_frames(int argc, char *argv[]);
bool pg_cmd_check(int argc, char *argv[]);

#endif /* CMD_PG_H */
