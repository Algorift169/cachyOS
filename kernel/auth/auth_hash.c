#include "auth_hash.h"
#include "arch/x86/io.h"
#include "drivers/timer.h"
#include "lib/string.h"
#include <stddef.h>

#define ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

typedef struct
{
    uint32_t state[8];
    uint64_t bits;
    uint8_t block[64];
    size_t used;
} sha256_ctx_t;

static const uint32_t sha_k[64] = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U,
    0xab1c5ed5U, 0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU,
    0x9bdc06a7U, 0xc19bf174U, 0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU,
    0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU, 0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
    0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U, 0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU,
    0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U, 0xa2bfe8a1U, 0xa81a664bU,
    0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U, 0x19a4c116U,
    0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U,
    0xc67178f2U};

static uint32_t load32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
static void store32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}
static void sha_transform(sha256_ctx_t *c, const uint8_t block[64])
{
    uint32_t w[64];
    for (uint32_t i = 0; i < 16; i++)
        w[i] = load32(block + i * 4);
    for (uint32_t i = 16; i < 64; i++)
    {
        uint32_t s0 = ROTR(w[i - 15], 7) ^ ROTR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = ROTR(w[i - 2], 17) ^ ROTR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = c->state[0], b = c->state[1], d = c->state[3], e = c->state[4], f = c->state[5],
             g = c->state[6], h = c->state[7], cc = c->state[2];
    for (uint32_t i = 0; i < 64; i++)
    {
        uint32_t s1 = ROTR(e, 6) ^ ROTR(e, 11) ^ ROTR(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + s1 + ch + sha_k[i] + w[i];
        uint32_t s0 = ROTR(a, 2) ^ ROTR(a, 13) ^ ROTR(a, 22);
        uint32_t maj = (a & b) ^ (a & cc) ^ (b & cc);
        uint32_t t2 = s0 + maj;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = cc;
        cc = b;
        b = a;
        a = t1 + t2;
    }
    c->state[0] += a;
    c->state[1] += b;
    c->state[2] += cc;
    c->state[3] += d;
    c->state[4] += e;
    c->state[5] += f;
    c->state[6] += g;
    c->state[7] += h;
}
static void sha_init(sha256_ctx_t *c)
{
    static const uint32_t s[8] = {0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
                                  0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U};
    memcpy(c->state, s, sizeof(s));
    c->bits = 0;
    c->used = 0;
}
static void sha_update(sha256_ctx_t *c, const uint8_t *p, size_t n)
{
    while (n)
    {
        size_t take = 64 - c->used;
        if (take > n)
            take = n;
        memcpy(c->block + c->used, p, take);
        c->used += take;
        p += take;
        n -= take;
        c->bits += (uint64_t)take * 8;
        if (c->used == 64)
        {
            sha_transform(c, c->block);
            c->used = 0;
        }
    }
}
static void sha_final(sha256_ctx_t *c, uint8_t out[32])
{
    uint64_t bits = c->bits;
    c->block[c->used++] = 0x80;
    if (c->used > 56)
    {
        while (c->used < 64)
            c->block[c->used++] = 0;
        sha_transform(c, c->block);
        c->used = 0;
    }
    while (c->used < 56)
        c->block[c->used++] = 0;
    for (int i = 7; i >= 0; i--)
    {
        c->block[56 + (7 - i)] = (uint8_t)(bits >> (i * 8));
    }
    sha_transform(c, c->block);
    for (int i = 0; i < 8; i++)
        store32(out + i * 4, c->state[i]);
}
static void hmac_sha256(const uint8_t *key, size_t key_len, const uint8_t *data, size_t data_len,
                        uint8_t out[32])
{
    uint8_t k[64], ik[64], ok[64], inner[32];
    memset(k, 0, sizeof(k));
    if (key_len > 64)
    {
        sha256_ctx_t sc;
        sha_init(&sc);
        sha_update(&sc, key, key_len);
        sha_final(&sc, k);
        key_len = 32;
    }
    else if (key_len)
        memcpy(k, key, key_len);
    for (size_t i = 0; i < 64; i++)
    {
        ik[i] = k[i] ^ 0x36;
        ok[i] = k[i] ^ 0x5c;
    }
    sha256_ctx_t sc;
    sha_init(&sc);
    sha_update(&sc, ik, 64);
    sha_update(&sc, data, data_len);
    sha_final(&sc, inner);
    sha_init(&sc);
    sha_update(&sc, ok, 64);
    sha_update(&sc, inner, 32);
    sha_final(&sc, out);
    auth_hash_clear(k, sizeof(k));
    auth_hash_clear(ik, sizeof(ik));
    auth_hash_clear(ok, sizeof(ok));
    auth_hash_clear(inner, sizeof(inner));
}

static bool rdrand_supported(void)
{
    uint32_t eax = 1, ebx = 0, ecx = 0, edx = 0;
    __asm__ volatile("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(eax) : "memory");
    return (ecx & (1U << 30)) != 0U;
}
static bool rdrand64(uint64_t *out)
{
    if (!rdrand_supported() || out == NULL)
        return false;
    uint64_t v;
    uint8_t ok = 0;
    __asm__ volatile("rdrand %0; setc %1" : "=r"(v), "=q"(ok)::"cc");
    if (!ok)
        return false;
    *out = v;
    return true;
}

bool auth_hash_generate_salt(uint8_t salt[AUTH_SALT_SIZE])
{
    if (salt == NULL)
        return false;
    uint64_t a, b;
    for (int i = 0; i < 100; i++)
    {
        if (rdrand64(&a) && rdrand64(&b))
        {
            memcpy(salt, &a, 8);
            memcpy(salt + 8, &b, 8);
            return true;
        }
    }
    return false;
}

bool auth_hash_password(const char *password, const uint8_t salt[AUTH_SALT_SIZE],
                        uint32_t iterations, uint8_t out[AUTH_HASH_SIZE])
{
    if (password == NULL || salt == NULL || out == NULL || iterations == 0 || iterations > 100000U)
        return false;
    uint8_t seed[AUTH_SALT_SIZE + 4];
    memcpy(seed, salt, AUTH_SALT_SIZE);
    seed[16] = 0;
    seed[17] = 0;
    seed[18] = 0;
    seed[19] = 1;
    uint8_t u[32], acc[32];
    memcpy(acc, seed, 32);
    auth_hash_clear(acc, sizeof(acc));
    hmac_sha256((const uint8_t *)password, strlen(password), seed, sizeof(seed), u);
    memcpy(acc, u, 32);
    for (uint32_t r = 1; r < iterations; r++)
    {
        hmac_sha256((const uint8_t *)password, strlen(password), u, 32, u);
        for (size_t i = 0; i < 32; i++)
            acc[i] ^= u[i];
    }
    memcpy(out, acc, 32);
    auth_hash_clear(seed, sizeof(seed));
    auth_hash_clear(u, sizeof(u));
    auth_hash_clear(acc, sizeof(acc));
    return true;
}

bool auth_hash_verify(const char *password, const uint8_t salt[AUTH_SALT_SIZE], uint32_t iterations,
                      const uint8_t expected[AUTH_HASH_SIZE])
{
    uint8_t actual[32];
    if (!auth_hash_password(password, salt, iterations, actual))
        return false;
    uint32_t diff = 0;
    for (size_t i = 0; i < 32; i++)
        diff |= (uint32_t)(actual[i] ^ expected[i]);
    auth_hash_clear(actual, sizeof(actual));
    return diff == 0;
}
void auth_hash_clear(void *buffer, size_t size)
{
    volatile uint8_t *p = (volatile uint8_t *)buffer;
    for (size_t i = 0; i < size; i++)
        p[i] = 0;
}

bool auth_hash_selftest(void)
{
    sha256_ctx_t ctx;
    sha_init(&ctx);
    const uint8_t abc[] = {"abc"};
    sha_update(&ctx, abc, 3);
    uint8_t digest[32];
    sha_final(&ctx, digest);
    static const uint8_t expected[32] = {0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
                                         0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
                                         0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
                                         0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};
    uint32_t diff = 0;
    for (size_t i = 0; i < 32; i++)
        diff |= (uint32_t)(digest[i] ^ expected[i]);
    auth_hash_clear(digest, sizeof(digest));
    return diff == 0;
}
