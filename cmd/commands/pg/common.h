#ifndef CMD_PG_COMMON_H
#define CMD_PG_COMMON_H

#include "mm/paging_inspect.h"
#include <stdbool.h>
#include <stdint.h>

bool pg_parse_u64(const char *str, uint64_t *out);
void pg_format_size(uint64_t bytes, char *buf, uint32_t buf_len);
void pg_format_flags(const paging_entry_flags_t *f, char *buf, uint32_t buf_len);
const char *pg_level_name(paging_level_t level);

#endif /* CMD_PG_COMMON_H */
