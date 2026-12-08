#include "cmd/commands/pg/common.h"
#include "lib/format.h"
#include "lib/string.h"

bool pg_parse_u64(const char *str, uint64_t *out) {
    if (!str || !*str || !out) {
        return false;
    }
    uint64_t val = 0ULL;
    uint32_t base = 10U;
    if (str[0] == '0' && (str[1] == 'x' || str[1] == 'X')) {
        base = 16U;
        str += 2;
        if (!*str) {
            return false;
        }
    }
    while (*str) {
        char c = *str++;
        uint64_t digit = 0ULL;
        if (c >= '0' && c <= '9') {
            digit = (uint64_t)(c - '0');
        } else if (base == 16U && c >= 'a' && c <= 'f') {
            digit = (uint64_t)(c - 'a' + 10);
        } else if (base == 16U && c >= 'A' && c <= 'F') {
            digit = (uint64_t)(c - 'A' + 10);
        } else {
            return false;
        }
        val = val * base + digit;
    }
    *out = val;
    return true;
}

void pg_format_size(uint64_t bytes, char *buf, uint32_t buf_len) {
    if (!buf || buf_len == 0U) {
        return;
    }
    if (bytes >= (1024ULL * 1024ULL * 1024ULL) &&
        (bytes % (1024ULL * 1024ULL * 1024ULL)) == 0ULL) {
        snprintf(buf, buf_len, "%llu GiB",
                 (unsigned long long)(bytes / (1024ULL * 1024ULL * 1024ULL)));
    } else if (bytes >= (1024ULL * 1024ULL) &&
               (bytes % (1024ULL * 1024ULL)) == 0ULL) {
        snprintf(buf, buf_len, "%llu MiB",
                 (unsigned long long)(bytes / (1024ULL * 1024ULL)));
    } else if (bytes >= 1024ULL && (bytes % 1024ULL) == 0ULL) {
        snprintf(buf, buf_len, "%llu KiB",
                 (unsigned long long)(bytes / 1024ULL));
    } else {
        snprintf(buf, buf_len, "%llu B", (unsigned long long)bytes);
    }
}

void pg_format_flags(const paging_entry_flags_t *f, char *buf,
                     uint32_t buf_len) {
    if (!f || !buf || buf_len == 0U) {
        return;
    }
    snprintf(buf, buf_len, "%s %s %s%s%s%s%s",
             f->present ? "P" : "-",
             f->writable ? "RW" : "RO",
             f->user ? "U" : "S",
             f->accessed ? " A" : "",
             f->dirty ? " D" : "",
             f->global ? " G" : "",
             f->nx ? " NX" : "");
}

const char *pg_level_name(paging_level_t level) {
    switch (level) {
    case PG_LEVEL_PML5:
        return "PML5";
    case PG_LEVEL_PML4:
        return "PML4";
    case PG_LEVEL_PDPT:
        return "PDPT";
    case PG_LEVEL_PD:
        return "PD";
    case PG_LEVEL_PT:
        return "PT";
    default:
        return "UNKNOWN";
    }
}
