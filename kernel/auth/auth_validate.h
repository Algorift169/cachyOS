#ifndef AUTH_VALIDATE_H
#define AUTH_VALIDATE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool auth_validate_username(const char *username);
bool auth_validate_password(const char *password);
bool auth_validate_uid_text(const char *text, uint32_t *uid);
bool auth_validate_uid(uint32_t uid);
#endif
