#include "kernel/cudo.h"
#include "drivers/timer.h"
#include "fs/vfs.h"
#include "kernel/log.h"
#include "kernel/rootfs.h"
#include "lib/format.h"
#include "lib/string.h"

#define CUDO_USERS_DB "/cudo/config/users.db"
#define CUDO_POLICY "/cudo/config/policy.conf"
#define CUDO_LOG "/system/logs/cudo.log"

static cudo_user_t users[CUDO_MAX_USERS];
static uint32_t user_count = 0U;

static uint64_t hash_password(uint32_t salt, const char *pw)
{
    uint64_t h = 14695981039346656037ULL ^ (uint64_t)salt;
    if (pw == NULL)
    {
        return h;
    }
    for (size_t i = 0; pw[i] != '\0'; i++)
    {
        h ^= (uint8_t)pw[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static bool save_users_db(void)
{
    char db_buf[1024];
    size_t pos = 0U;
    for (uint32_t i = 0; i < user_count; i++)
    {
        char line[128];
        int n = snprintf(line, sizeof(line), "%u:%u:%s:%u:%llx:%u\n", users[i].uid, users[i].gid,
                         users[i].username, users[i].salt, (unsigned long long)users[i].pw_hash,
                         users[i].allow_cudo ? 1U : 0U);
        if (n > 0 && pos + (size_t)n < sizeof(db_buf))
        {
            memcpy(db_buf + pos, line, (size_t)n);
            pos += (size_t)n;
        }
    }

    uint32_t saved_uid = vfs_get_uid();
    uint32_t saved_gid = vfs_get_gid();
    vfs_set_credentials(0U, 0U);

    int fd = vfs_open(CUDO_USERS_DB, VFS_O_WRONLY | VFS_O_CREAT | VFS_O_TRUNC);
    if (fd < 0)
    {
        vfs_set_credentials(saved_uid, saved_gid);
        return false;
    }
    if (pos > 0U)
    {
        (void)vfs_write(fd, db_buf, (uint32_t)pos);
    }
    vfs_close(fd);
    (void)vfs_chmod(CUDO_USERS_DB, 0600U);
    (void)vfs_sync(CUDO_USERS_DB);

    vfs_set_credentials(saved_uid, saved_gid);
    return true;
}

bool cudo_user_exists(const char *username)
{
    if (username == NULL)
    {
        return false;
    }
    for (uint32_t i = 0; i < user_count; i++)
    {
        if (strcmp(users[i].username, username) == 0)
        {
            return true;
        }
    }
    return false;
}

static void load_users_db(void)
{
    int fd = vfs_open(CUDO_USERS_DB, VFS_O_RDONLY);
    if (fd < 0)
    {
        return;
    }
    char buf[1024];
    int32_t n = vfs_read(fd, buf, sizeof(buf) - 1U);
    vfs_close(fd);
    if (n <= 0)
    {
        return;
    }
    buf[n] = '\0';

    user_count = 0U;
    char *p = buf;
    while (*p != '\0' && user_count < CUDO_MAX_USERS)
    {
        char *eol = strchr(p, '\n');
        if (eol != NULL)
        {
            *eol = '\0';
        }
        if (*p != '\0')
        {
            cudo_user_t u;
            memset(&u, 0, sizeof(u));
            /* Parse uid:gid:name:salt:hexhash:allow */
            uint32_t field = 0U;
            char *tok = p;
            while (tok != NULL && field < 6U)
            {
                char *sep = strchr(tok, ':');
                if (sep != NULL)
                {
                    *sep = '\0';
                }
                if (field == 0U)
                {
                    for (size_t i = 0; tok[i]; i++)
                    {
                        u.uid = u.uid * 10U + (uint32_t)(tok[i] - '0');
                    }
                }
                else if (field == 1U)
                {
                    for (size_t i = 0; tok[i]; i++)
                    {
                        u.gid = u.gid * 10U + (uint32_t)(tok[i] - '0');
                    }
                }
                else if (field == 2U)
                {
                    strncpy(u.username, tok, CUDO_NAME_MAX - 1U);
                }
                else if (field == 3U)
                {
                    for (size_t i = 0; tok[i]; i++)
                    {
                        u.salt = u.salt * 10U + (uint32_t)(tok[i] - '0');
                    }
                }
                else if (field == 4U)
                {
                    for (size_t i = 0; tok[i]; i++)
                    {
                        char c = tok[i];
                        uint64_t v = (c >= '0' && c <= '9')   ? (uint64_t)(c - '0')
                                     : (c >= 'a' && c <= 'f') ? (uint64_t)(c - 'a' + 10)
                                                              : (uint64_t)(c - 'A' + 10);
                        u.pw_hash = (u.pw_hash << 4) | v;
                    }
                }
                else if (field == 5U)
                {
                    u.allow_cudo = (tok[0] == '1');
                }
                tok = (sep != NULL) ? (sep + 1) : NULL;
                field++;
            }
            if (u.username[0] != '\0')
            {
                users[user_count++] = u;
            }
        }
        if (eol == NULL)
        {
            break;
        }
        p = eol + 1;
    }
}

bool cudo_init(void)
{
    vfs_stat_t st;
    if (!vfs_stat(CUDO_POLICY, &st))
    {
        int fd = vfs_open(CUDO_POLICY, VFS_O_WRONLY | VFS_O_CREAT);
        if (fd >= 0)
        {
            const char *pol = "require_auth=true\naudit=true\n";
            (void)vfs_write(fd, pol, (uint32_t)strlen(pol));
            vfs_close(fd);
            (void)vfs_chmod(CUDO_POLICY, 0600U);
        }
    }

    load_users_db();
    if (user_count == 0U)
    {
        (void)cudo_create_user(0U, 0U, "root", "cachyroot", true);
    }

    rootfs_append_log(CUDO_LOG, "CUDO security subsystem initialized");
    klog_ok("cudo", "CUDO initialized (%u user(s) loaded)", user_count);
    return true;
}

bool cudo_create_user(uint32_t uid, uint32_t gid, const char *username, const char *password,
                      bool allow_cudo)
{
    if (username == NULL || password == NULL || user_count >= CUDO_MAX_USERS)
    {
        return false;
    }
    for (uint32_t i = 0; i < user_count; i++)
    {
        if (strcmp(users[i].username, username) == 0 || users[i].uid == uid)
        {
            return false;
        }
    }
    cudo_user_t u;
    memset(&u, 0, sizeof(u));
    u.uid = uid;
    u.gid = gid;
    strncpy(u.username, username, CUDO_NAME_MAX - 1U);
    u.salt = (uint32_t)timer_get_ticks() ^ (uid * 2654435761U) ^ 0xA5A55A5AU;
    u.pw_hash = hash_password(u.salt, password);
    u.allow_cudo = allow_cudo;

    users[user_count++] = u;
    if (!save_users_db())
    {
        return false;
    }

    char msg[96];
    snprintf(msg, sizeof(msg), "Created user '%s' (uid=%u, gid=%u)", username, uid, gid);
    rootfs_append_log(CUDO_LOG, msg);
    return true;
}

bool cudo_authenticate(const char *username, const char *password, cudo_user_t *out_user)
{
    if (username == NULL || password == NULL)
    {
        return false;
    }
    for (uint32_t i = 0; i < user_count; i++)
    {
        if (strcmp(users[i].username, username) == 0)
        {
            uint64_t h = hash_password(users[i].salt, password);
            if (h == users[i].pw_hash)
            {
                if (out_user != NULL)
                {
                    *out_user = users[i];
                }
                return true;
            }
            rootfs_append_log(CUDO_LOG, "AUTH FAILURE: invalid password");
            return false;
        }
    }
    rootfs_append_log(CUDO_LOG, "AUTH FAILURE: unknown user");
    return false;
}

bool cudo_exec(const char *username, const char *password, bool (*privileged_fn)(void *arg),
               void *arg)
{
    if (privileged_fn == NULL)
    {
        return false;
    }
    cudo_user_t u;
    if (!cudo_authenticate(username, password, &u))
    {
        return false;
    }
    if (!u.allow_cudo && u.uid != 0U)
    {
        char msg[96];
        snprintf(msg, sizeof(msg), "DENIED cudo_exec for '%s'", username);
        rootfs_append_log(CUDO_LOG, msg);
        return false;
    }

    char msg[96];
    snprintf(msg, sizeof(msg), "GRANTED cudo_exec for '%s'", username);
    rootfs_append_log(CUDO_LOG, msg);

    uint32_t saved_uid = vfs_get_uid();
    uint32_t saved_gid = vfs_get_gid();
    vfs_set_credentials(0U, 0U);
    bool ok = privileged_fn(arg);
    vfs_set_credentials(saved_uid, saved_gid);
    return ok;
}
