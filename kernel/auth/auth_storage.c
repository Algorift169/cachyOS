#include "auth_storage.h"
#include "auth_hash.h"
#include "fs/vfs.h"
#include "kernel/log.h"
#include "lib/format.h"
#include "lib/string.h"

#define AUTH_DIR "/system/services/auth"
#define GUEST_DIR "/system/services/auth/guests"
#define ROOT_FILE "/system/services/auth/root.auth"
#define UID_FILE "/system/services/auth/uid.state"

static bool read_text(const char *path, char *buf, size_t cap)
{
    vfs_stat_t st;
    if (!vfs_stat(path, &st) || st.type != VFS_TYPE_FILE || st.size >= cap)
        return false;
    int fd = vfs_open(path, VFS_O_RDONLY);
    if (fd < 0)
        return false;
    int32_t n = vfs_read(fd, buf, (uint32_t)(cap - 1));
    vfs_close(fd);
    if (n < 0)
        return false;
    buf[n] = '\0';
    return true;
}
static bool write_text(const char *path, const char *text)
{
    char tmp[320];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    size_t n = strlen(text);
    int fd = vfs_open(tmp, VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
    if (fd < 0)
        return false;
    bool ok = (size_t)vfs_write(fd, text, (uint32_t)n) == n;
    vfs_close(fd);
    (void)vfs_sync(tmp);
    char verify[2048];
    if (!ok || !read_text(tmp, verify, sizeof(verify)) || strcmp(verify, text) != 0)
    {
        (void)vfs_unlink(tmp);
        return false;
    }
    vfs_stat_t st;
    if (vfs_stat(path, &st))
    {
        (void)vfs_unlink(path);
    }
    fd = vfs_open(path, VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
    if (fd < 0)
    {
        (void)vfs_unlink(tmp);
        return false;
    }
    ok = (size_t)vfs_write(fd, text, (uint32_t)n) == n;
    vfs_close(fd);
    (void)vfs_sync(path);
    (void)vfs_unlink(tmp);
    return ok;
}

static void hex_encode(const uint8_t *p, size_t n, char *out)
{
    static const char h[] = "0123456789abcdef";
    for (size_t i = 0; i < n; i++)
    {
        out[i * 2] = h[p[i] >> 4];
        out[i * 2 + 1] = h[p[i] & 15];
    }
    out[n * 2] = '\0';
}
static bool hex_decode(const char *text, uint8_t *out, size_t n)
{
    if (!text || strlen(text) != n * 2)
        return false;
    for (size_t i = 0; i < n; i++)
    {
        uint8_t v = 0;
        for (int j = 0; j < 2; j++)
        {
            char c = text[i * 2 + j];
            uint8_t x = (c >= '0' && c <= '9')   ? (uint8_t)(c - '0')
                        : (c >= 'a' && c <= 'f') ? (uint8_t)(c - 'a' + 10)
                        : (c >= 'A' && c <= 'F') ? (uint8_t)(c - 'A' + 10)
                                                 : 0xff;
            if (x == 0xff)
                return false;
            v = (uint8_t)((v << 4) | x);
        }
        out[i] = v;
    }
    return true;
}

static bool find_field(char *text, const char *field, char *out, size_t cap)
{
    size_t fl = strlen(field);
    char *p = text;
    while (p && *p)
    {
        char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len > fl + 1U && strncmp(p, field, fl) == 0 && p[fl] == '=')
        {
            size_t vl = len - fl - 1U;
            if (vl >= cap)
                return false;
            memcpy(out, p + fl + 1U, vl);
            out[vl] = '\0';
            return true;
        }
        if (!e)
            break;
        p = e + 1U;
    }
    return false;
}
static bool parse_uint(const char *text, uint32_t *out)
{
    if (!text || !out)
        return false;
    uint32_t v = 0;
    for (size_t i = 0; text[i] != '\0'; i++)
    {
        if (text[i] < '0' || text[i] > '9')
            return false;
        v = v * 10U + (uint32_t)(text[i] - '0');
    }
    *out = v;
    return true;
}
static bool parse_account(char *text, auth_account_t *a)
{
    memset(a, 0, sizeof(*a));
    char type[16], uid[16], user[AUTH_USERNAME_MAX], pwmode[16], salt[33], hash[65], iter[16],
        disabled[16];
    if (!find_field(text, "TYPE", type, sizeof(type)) ||
        !find_field(text, "UID", uid, sizeof(uid)) ||
        !find_field(text, "USERNAME", user, sizeof(user)) ||
        !find_field(text, "PASSWORD_MODE", pwmode, sizeof(pwmode)) ||
        !find_field(text, "SALT", salt, sizeof(salt)) ||
        !find_field(text, "HASH", hash, sizeof(hash)) ||
        !find_field(text, "ITERATIONS", iter, sizeof(iter)))
        return false;
    (void)find_field(text, "DISABLED", disabled, sizeof(disabled));
    if (strcmp(type, "ROOT") == 0)
        a->type = AUTH_TYPE_ROOT;
    else if (strcmp(type, "GUEST") == 0)
        a->type = AUTH_TYPE_GUEST;
    else
        return false;
    if (strlen(uid) != 3 || (uid[0] == '0' && a->type != AUTH_TYPE_ROOT))
        return false;
    if (!parse_uint(uid, &a->uid) || !parse_uint(iter, &a->iterations))
        return false;
    strncpy(a->username, user, AUTH_USERNAME_MAX - 1);
    a->username[AUTH_USERNAME_MAX - 1] = '\0';
    a->passwordless = strcmp(pwmode, "PASSWORDLESS") == 0;
    a->disabled = strcmp(disabled, "true") == 0;
    if (!hex_decode(salt, a->salt, AUTH_SALT_SIZE) || !hex_decode(hash, a->hash, AUTH_HASH_SIZE) ||
        a->iterations == 0 || a->iterations > 100000U)
        return false;
    return true;
}

static bool format_account(const auth_account_t *a, char *out, size_t cap)
{
    char salt[33], hash[65];
    hex_encode(a->salt, AUTH_SALT_SIZE, salt);
    hex_encode(a->hash, AUTH_HASH_SIZE, hash);
    int n = snprintf(out, (uint32_t)cap,
                     "VERSION=1\nTYPE=%s\nUID=%03u\nUSERNAME=%s\nPASSWORD_MODE=%s\nSALT=%s\nHASH=%"
                     "s\nITERATIONS=%u\nDISABLED=%s\n",
                     a->type == AUTH_TYPE_ROOT ? "ROOT" : "GUEST", a->uid, a->username,
                     a->passwordless ? "PASSWORDLESS" : "HASHED", salt, hash, a->iterations,
                     a->disabled ? "true" : "false");
    return n > 0 && (size_t)n < cap;
}

bool auth_storage_init(void)
{
    vfs_stat_t st;
    if (!vfs_stat("/system/services", &st) || st.type != VFS_TYPE_DIR)
        return false;
    if (!vfs_stat(AUTH_DIR, &st))
    {
        if (!vfs_mkdir(AUTH_DIR))
            return false;
    }
    if (!vfs_stat(GUEST_DIR, &st))
    {
        if (!vfs_mkdir(GUEST_DIR))
            return false;
    }
    return vfs_stat(AUTH_DIR, &st) && st.type == VFS_TYPE_DIR && vfs_stat(GUEST_DIR, &st) &&
           st.type == VFS_TYPE_DIR;
}

bool auth_storage_root_status(bool *exists, bool *corrupt)
{
    if (!exists || !corrupt)
        return false;
    vfs_stat_t st;
    *exists = vfs_stat(ROOT_FILE, &st) && st.type == VFS_TYPE_FILE;
    *corrupt = false;
    if (!*exists)
        return true;
    char buf[2048];
    if (!read_text(ROOT_FILE, buf, sizeof(buf)))
    {
        *corrupt = true;
        return true;
    }
    auth_account_t a;
    if (!parse_account(buf, &a) || a.type != AUTH_TYPE_ROOT || a.uid < 1 || a.uid > 99)
    {
        klog_error("auth", "root record corrupt");
        *corrupt = true;
    }
    return true;
}
bool auth_storage_read_root(auth_account_t *out)
{
    char buf[2048];
    if (!out || !read_text(ROOT_FILE, buf, sizeof(buf)))
    {
        klog_error("auth", "root record read failed");
        return false;
    }
    if (!parse_account(buf, out) || out->type != AUTH_TYPE_ROOT || out->uid < 1 || out->uid > 99)
    {
        klog_error("auth", "root record parse failed");
        return false;
    }
    return true;
}
bool auth_storage_write_root(const auth_account_t *a)
{
    char buf[2048];
    if (!a || !format_account(a, buf, sizeof(buf)))
        return false;
    return write_text(ROOT_FILE, buf);
}

static bool guest_path(uint32_t uid, char *path, size_t cap)
{
    if (uid < 100 || uid > 199)
        return false;
    snprintf(path, (uint32_t)cap, "%s/%03u.auth", GUEST_DIR, uid);
    return true;
}
bool auth_storage_read_guest(uint32_t uid, auth_account_t *out)
{
    char path[256], buf[2048];
    if (!out || !guest_path(uid, path, sizeof(path)) || !read_text(path, buf, sizeof(buf)))
        return false;
    return parse_account(buf, out) && out->type == AUTH_TYPE_GUEST && out->uid == uid &&
           uid >= 100 && uid <= 199;
}
bool auth_storage_write_guest(const auth_account_t *a)
{
    char path[256], buf[2048];
    if (!a || !guest_path(a->uid, path, sizeof(path)) || !format_account(a, buf, sizeof(buf)))
        return false;
    return write_text(path, buf);
}
bool auth_storage_remove_guest(uint32_t uid)
{
    char path[256];
    if (!guest_path(uid, path, sizeof(path)))
        return false;
    return vfs_unlink(path);
}
bool auth_storage_list_guests(auth_account_t *out, uint32_t max_count, uint32_t *count)
{
    if (!out || !count)
        return false;
    *count = 0;
    for (uint32_t uid = 100; uid <= 199 && *count < max_count; uid++)
    {
        auth_account_t a;
        if (auth_storage_read_guest(uid, &a))
        {
            out[(*count)++] = a;
            if (*count >= max_count)
                break;
        }
    }
    return true;
}
static bool parse_uint(const char *text, uint32_t *out);
bool auth_storage_read_uid_state(uint32_t *next_guest, uint32_t deleted_bitmap[4])
{
    if (!next_guest || !deleted_bitmap)
        return false;
    *next_guest = 100;
    memset(deleted_bitmap, 0, 16);
    char buf[2048];
    if (!read_text(UID_FILE, buf, sizeof(buf)))
        return true;
    char *p = buf;
    while (p && *p)
    {
        char *e = strchr(p, '\n');
        if (e)
            *e = '\0';
        uint32_t uid = 0;
        if (strncmp(p, "NEXT_GUEST=", 11) == 0 && parse_uint(p + 11, next_guest))
        {
        }
        else if (strncmp(p, "DELETED=", 8) == 0 && parse_uint(p + 8, &uid) && uid >= 100 &&
                 uid <= 199)
        {
            deleted_bitmap[(uid - 100) / 32] |= 1U << ((uid - 100) % 32);
        }
        p = e ? (e + 1) : NULL;
    }
    return true;
}
bool auth_storage_write_uid_state(uint32_t next_guest, const uint32_t deleted_bitmap[4])
{
    char buf[2048], line[64];
    int n = snprintf(buf, sizeof(buf), "VERSION=1\nNEXT_GUEST=%u\n", next_guest);
    if (n < 0)
        return false;
    for (uint32_t uid = 100; uid <= 199; uid++)
    {
        if (deleted_bitmap[(uid - 100) / 32] & 1U << ((uid - 100) % 32))
        {
            snprintf(line, sizeof(line), "DELETED=%u\n", uid);
            size_t used = strlen(buf);
            size_t len = strlen(line);
            if (used + len + 1U < sizeof(buf))
                memcpy(buf + used, line, len + 1U);
        }
    }
    return write_text(UID_FILE, buf);
}
