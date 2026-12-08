#ifndef AUTH_HASH_H
#define AUTH_HASH_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define AUTH_HASH_SIZE 32U
#define AUTH_SALT_SIZE 16U
bool auth_hash_generate_salt(uint8_t salt[AUTH_SALT_SIZE]);
bool auth_hash_password(const char *password, const uint8_t salt[AUTH_SALT_SIZE],
                        uint32_t iterations, uint8_t out[AUTH_HASH_SIZE]);
bool auth_hash_verify(const char *password, const uint8_t salt[AUTH_SALT_SIZE], uint32_t iterations,
                      const uint8_t expected[AUTH_HASH_SIZE]);
void auth_hash_clear(void *buffer, size_t size);
bool auth_hash_selftest(void);
#endif
