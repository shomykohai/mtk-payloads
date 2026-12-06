/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <lib/libc.h>
#include "registers.h"
#include "top.h"
#include "kdf.h"
#include "pka.h"
#include "ccc.h"
#include <crypto/ssr/ssr.h>

#ifndef CONFIG_SSR_BASE
#define CONFIG_SSR_BASE 0
#endif

volatile uptr ssr_base = CONFIG_SSR_BASE;

int ssr_hw_init(void) {
    int status = ssr_cc_init();
    return status;
}

u64 ssr_lcs_get(void) {
    ssr_ccc_clk(true);
    ssr_kdf_clk(true);
    u64 val = ssr_get_lcs();
    ssr_kdf_clk(false);
    ssr_ccc_clk(false);
    return val;
}

void ssr_set_base(uptr base_addr) {
    ssr_base = (base_addr & ~0xFFFFUL);
}

uptr ssr_get_base(void) {
    return ssr_base;
}

int ssr_key_derive(const u8 *label, u32 label_len,
                          const u8 *context, u32 context_len,
                          u8 *out, u32 out_len)
{
    u8  input[SSR_KDF_CMAC_FIN_MAX];
    u8 *p = input;
    int status;

    if (!label || !context || !out)
        return SSR_KDF_ERR_NULL_PTR;
    if (!label_len || !context_len || !out_len)
        return SSR_KDF_ERR_NULL_PTR;
    if (label_len >= 65 || context_len >= 65)
        return SSR_KDF_ERR_BAD_SIZE;
    if (label_len + context_len >= 65)
        return SSR_KDF_ERR_BAD_SIZE;

    /* TODO: Verify policy against LCS */

    memcpy(p, label, label_len);
    p += label_len;

    *p++ = 0x00;

    memcpy(p, context, context_len);
    p += context_len;

    *p = (u8)(out_len << 3);

    ssr_kdf_clk(true);
    status = ssr_kdf_kbkdf_cmac_counter(
            FUSE_KDR,
            NULL,
            AES_256,
            input,
            (u32)(p - input) + 1,
            out,
            out_len);

    ssr_kdf_clk(false);

    return status;
}

int ssr_rsa_2048(u32* sign, u8* exp, u32* modulus, u32* result) {
    ssr_pka_clk(true);
    int status = pka_rsa_modexp(SSR_PKA_RSA_MODE_2048, result, sign, exp, modulus, PKA_RSA_SIGN_TIMEOUT);
    ssr_pka_clk(false);

    return status;
}

int ssr_rsa_3072(u32* sign, u8* exp, u32* modulus, u32* result) {
    ssr_pka_clk(true);
    int status = pka_rsa_modexp(SSR_PKA_RSA_MODE_3072, result, sign, exp, modulus, PKA_RSA_SIGN_TIMEOUT);
    ssr_pka_clk(false);
    return status;
}

int ssr_ecdh_gen_key_p256(u8 *priv_key, u8 *pub_x, u8 *pub_y) {
    const u32 *ops[] = { (u32 *)priv_key, NULL, NULL, NULL, NULL, NULL };
    ssr_pka_clk(true);
    int status = pka_ecc_op(SSR_PKA_ECC_CURVE_NIST_P256, SSR_PKA_OP_ECC_GENKEY, ops, 1, (u32 *)pub_x, (u32 *)pub_y);
    ssr_pka_clk(false);
    return status;
}

int ssr_ecdh_gen_key_p384(u8 *priv_key, u8 *pub_x, u8 *pub_y) {
    const u32 *ops[] = { (u32 *)priv_key, NULL, NULL, NULL, NULL, NULL };
    ssr_pka_clk(true);
    int status = pka_ecc_op(SSR_PKA_ECC_CURVE_NIST_P384, SSR_PKA_OP_ECC_GENKEY, ops, 1, (u32 *)pub_x, (u32 *)pub_y);
    ssr_pka_clk(false);
    return status;
}

int ssr_ecdsa_sign_p256(u8 *priv_key, u8 *ephem_k, u8 *hash, u8 *sign_r, u8 *sign_s) {
    const u32 *ops[] = { (u32 *)priv_key, NULL, (u32 *)ephem_k, NULL, (u32 *)hash, NULL };
    ssr_pka_clk(true);
    int status = pka_ecc_op(SSR_PKA_ECC_CURVE_NIST_P256, SSR_PKA_OP_ECC_SIGN_P256, ops, 3, (u32 *)sign_r, (u32 *)sign_s);
    ssr_pka_clk(false);
    return status;
}

int ssr_ecdsa_sign_p384(u8 *priv_key, u8 *ephem_k, u8 *hash, u8 *sign_r, u8 *sign_s) {
    const u32 *ops[] = { (u32 *)priv_key, NULL, (u32 *)ephem_k, NULL, (u32 *)hash, NULL };
    ssr_pka_clk(true);
    int status = pka_ecc_op(SSR_PKA_ECC_CURVE_NIST_P384, SSR_PKA_OP_ECC_SIGN_P384, ops, 3, (u32 *)sign_r, (u32 *)sign_s);
    ssr_pka_clk(false);
    return status;
}

int ssr_ecdsa_vfy_p256(u8 *pub_x, u8 *pub_y, u8 *hash, u8 *sig_r, u8 *sig_s, u8 *sig_r_prime) {
    const u32 *ops[] = { (u32 *)sig_r, (u32 *)pub_x, (u32 *)pub_y, (u32 *)sig_s, (u32 *)hash, NULL };
    ssr_pka_clk(true);
    int status = pka_ecc_op(SSR_PKA_ECC_CURVE_NIST_P256, SSR_PKA_OP_ECC_VERIFY_P256, ops, 5, (u32 *)sig_r_prime, NULL);
    ssr_pka_clk(false);
    return status;
}

int ssr_ecdsa_vfy_p384(u8 *pub_x, u8 *pub_y, u8 *hash, u8 *sig_r, u8 *sig_s, u8 *sig_r_prime) {
    const u32 *ops[] = { (u32 *)sig_r, (u32 *)pub_x, (u32 *)pub_y, (u32 *)sig_s, (u32 *)hash, NULL };
    ssr_pka_clk(true);
    int status = pka_ecc_op(SSR_PKA_ECC_CURVE_NIST_P384, SSR_PKA_OP_ECC_VERIFY_P384, ops, 5, (u32 *)sig_r_prime, NULL);
    ssr_pka_clk(false);
    return status;
}

int ssr_sha256(u8* in, size_t inlen, u8* out) {
    int status = 0;

    if (in == NULL) {
        return 2;
    }
    if (inlen == 0) {
        return 1;
    }

    ssr_ccc_clk(true);
    ssr_ccc_set_clk_rate(4);
    status = ssr_ccc_sha256(in, inlen, out);
    ssr_ccc_set_clk_rate(0);
    ssr_ccc_clk(false);
    return status;
}

int ssr_sha256_init(ssr_sha256_ctx* ctx) {
    int status = 0;

    if (ctx == NULL) {
        return -1;
    }

    ssr_ccc_clk(true);
    ssr_ccc_set_clk_rate(4);
    status = ssr_ccc_sha256_init(ctx);
    if (status != 0) {
        ssr_ccc_set_clk_rate(0);
        ssr_ccc_clk(false);
    }

    return status;
}

int ssr_sha256_process(ssr_sha256_ctx* ctx, u8* in, size_t inlen) {
    int status = 2;

    if (ctx != NULL && in != NULL) {
        if (inlen == 0) {
            return 1;
        }

        if (0xfffff0 < inlen) {
            do {
                status = ssr_ccc_sha256_process(ctx, in, 0xfffff0);
                if (status != 0) goto err;

                inlen -= 0xfffff0;
                in += 0xfffff0;
            } while (0xfffff0 < inlen);
        }

        status = ssr_ccc_sha256_process(ctx, in, inlen);
        if (status == 0) {
            return SSR_OK;
        }
    }

err:
    ssr_ccc_set_clk_rate(0);
    ssr_ccc_clk(false);

    return status;
}

int ssr_sha256_done(ssr_sha256_ctx *ctx, u8* out) {
    int status = 0;

    if (ctx != NULL && out != NULL) {
        status = ssr_ccc_sha256_done(ctx, out);
    }

    ssr_ccc_set_clk_rate(0);
    ssr_ccc_clk(false);
    return status;
}

int ssr_sha384(u8* in, size_t inlen, u8* out) {
    int status = 0;

    if (in == NULL) {
        return 2;
    }
    if (inlen == 0) {
        return 1;
    }

    ssr_ccc_clk(true);
    ssr_ccc_set_clk_rate(4);
    status = ssr_ccc_sha384(in, inlen, out);
    ssr_ccc_set_clk_rate(0);
    ssr_ccc_clk(false);
    return status;
}

int ssr_sha384_init(ssr_sha384_ctx* ctx) {
    int status = 0;

    if (ctx == NULL) {
        return -1;
    }

    ssr_ccc_clk(true);
    ssr_ccc_set_clk_rate(4);
    status = ssr_ccc_sha384_init(ctx);
    if (status != 0) {
        ssr_ccc_set_clk_rate(0);
        ssr_ccc_clk(false);
    }

    return status;
}

int ssr_sha384_process(ssr_sha384_ctx* ctx, u8* in, size_t inlen) {
    int status = 2;

    if (ctx != NULL && in != NULL) {
        if (inlen == 0) {
            return 1;
        }

        if (0xfffff0 < inlen) {
            do {
                status = ssr_ccc_sha384_process(ctx, in, 0xfffff0);
                if (status != 0) goto err;

                inlen -= 0xfffff0;
                in += 0xfffff0;
            } while (0xfffff0 < inlen);
        }

        status = ssr_ccc_sha384_process(ctx, in, inlen);
        if (status == 0) {
            return SSR_OK;
        }
    }

err:
    ssr_ccc_set_clk_rate(0);
    ssr_ccc_clk(false);

    return status;
}

int ssr_sha384_done(ssr_sha384_ctx *ctx, u8* out) {
    int status = 0;

    if (ctx != NULL && out != NULL) {
        status = ssr_ccc_sha384_done(ctx, out);
    }

    ssr_ccc_set_clk_rate(0);
    ssr_ccc_clk(false);
    return status;
}
