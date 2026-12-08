#ifndef KERNEL_CUDO_H
#define KERNEL_CUDO_H

#include <stdbool.h>
#include <stdint.h>

#define CUDO_MAX_USERS 16U
#define CUDO_NAME_MAX  32U

typedef struct {
    uint32_t uid;
    uint32_t gid;
    char username[CUDO_NAME_MAX];
    uint32_t salt;
    uint64_t pw_hash;
    bool allow_cudo;
} cudo_user_t;

bool cudo_init(void);
bool cudo_user_exists(const char *username);
bool cudo_create_user(uint32_t uid, uint32_t gid, const char *username,
                      const char *password, bool allow_cudo);
bool cudo_authenticate(const char *username, const char *password,
                       cudo_user_t *out_user);
bool cudo_exec(const char *username, const char *password,
               bool (*privileged_fn)(void *arg), void *arg);

#endif /* KERNEL_CUDO_H */
