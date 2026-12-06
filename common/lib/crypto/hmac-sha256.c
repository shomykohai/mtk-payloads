/*
 * hmac-sha256.c
 * Copyright (C) 2017 Adrian Perez <aperez@igalia.com>
 *
 * Distributed under terms of the MIT license.
 */

#include <lib/crypto/hmac-sha256.h>
#include <lib/crypto/sha256.h>

/*
 * HMAC(H, K) == H(K ^ opad, H(K ^ ipad, text))
 *
 *    H: Hash function (sha256)
 *    K: Secret key
 *    B: Block byte length
 *    L: Byte length of hash function output
 *
 * https://tools.ietf.org/html/rfc2104
 */

#define B (HMAC_SHA256_BLOCK_SIZE)
#define L (SHA256_DIGEST_SIZE)

#define I_PAD 0x36
#define O_PAD 0x5C

void hmac_sha256_init(hmac_sha256_t *ctx, const uint8_t *key, size_t key_len) {
    uint8_t kh[L];

    /*
     * If the key length is bigger than the buffer size B, apply the hash
     * function to it first and use the result instead.
     */
    if (key_len > B) {
        sha256_init(&ctx->sha);
        sha256_update(&ctx->sha, key, key_len);
        sha256_final(&ctx->sha, kh);
        key     = kh;
        key_len = L;
    }

    /*
     * (1) append zeros to the end of K to create a B byte string
     *     (e.g., if K is of length 20 bytes and B=64, then K will be
     *     appended with 44 zero bytes 0x00)
     * (2) XOR (bitwise exclusive-OR) the B byte string computed in step
     *     (1) with ipad
     */
    for (size_t i = 0; i < key_len; i++)
        ctx->pad[i] = I_PAD ^ key[i];

    for (size_t i = key_len; i < B; i++)
        ctx->pad[i] = I_PAD ^ 0;

    /*
     * (3) append the stream of data 'text' to the B byte string resulting
     *     from step (2)
     */
    sha256_init(&ctx->sha);
    sha256_update(&ctx->sha, ctx->pad, B);
}

void hmac_sha256_update(hmac_sha256_t *ctx, const uint8_t *data, size_t len) {
    sha256_update(&ctx->sha, data, len);
}

void hmac_sha256_final(hmac_sha256_t *ctx, uint8_t out[HMAC_SHA256_DIGEST_SIZE]) {
    /* (4) apply H to the stream generated in step (3) */
    sha256_final(&ctx->sha, out);

    /*
     * (5) XOR (bitwise exclusive-OR) the B byte string computed in
     *     step (1) with opad
     *
     * NOTE: the pad still holds K ^ ipad, so one more XOR gets it there.
     */
    for (size_t i = 0; i < B; i++)
        ctx->pad[i] ^= I_PAD ^ O_PAD;

    /*
     * (6) append the H result from step (4) to the B byte string
     *     resulting from step (5)
     * (7) apply H to the stream generated in step (6) and output
     *     the result
     */
    sha256_init(&ctx->sha);
    sha256_update(&ctx->sha, ctx->pad, B);
    sha256_update(&ctx->sha, out, L);
    sha256_final(&ctx->sha, out);
}

void hmac_sha256(uint8_t out[HMAC_SHA256_DIGEST_SIZE], const uint8_t *data, size_t data_len,
                 const uint8_t *key, size_t key_len) {
    hmac_sha256_t ctx;

    hmac_sha256_init(&ctx, key, key_len);
    hmac_sha256_update(&ctx, data, data_len);
    hmac_sha256_final(&ctx, out);
}
