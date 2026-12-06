/*
 * hmac-sha256.h
 * Copyright (C) 2017 Adrian Perez <aperez@igalia.com>
 *
 * Distributed under terms of the MIT license.
 */

#ifndef HMAC_SHA256_H
#define HMAC_SHA256_H

#include <stddef.h>
#include <stdint.h>
#include <lib/crypto/sha256.h>

#define HMAC_SHA256_DIGEST_SIZE 32 /* Same as SHA-256's output size. */
#define HMAC_SHA256_BLOCK_SIZE  64

void hmac_sha256(uint8_t out[HMAC_SHA256_DIGEST_SIZE], const uint8_t *data, size_t data_len,
                 const uint8_t *key, size_t key_len);

typedef struct {
    sha256_t sha;
    uint8_t pad[HMAC_SHA256_BLOCK_SIZE];
} hmac_sha256_t;

void hmac_sha256_init(hmac_sha256_t *ctx, const uint8_t *key, size_t key_len);
void hmac_sha256_update(hmac_sha256_t *ctx, const uint8_t *data, size_t len);
void hmac_sha256_final(hmac_sha256_t *ctx, uint8_t out[HMAC_SHA256_DIGEST_SIZE]);

#endif /* !HMAC_SHA256_H */
