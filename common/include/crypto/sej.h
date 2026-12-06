/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2025-2026 Shomy
 */

#ifndef SEJ_H
#define SEJ_H

#include <types.h>

#define AES_CFG_SZ                  (16)
#define AES_BLK_SZ                  (16)
#define SEJ_AES_MAX_KEY_SZ          (32)
#define SEJ_HW_KEY_SZ               (16)

/******************************************************************************
 * TYPE DEFINITIONS
 ******************************************************************************/
typedef enum {
	AES_ECB_MODE,
	AES_CBC_MODE
} __attribute__((packed)) AES_MODE;

typedef enum {
	AES_DEC,
	AES_ENC
} __attribute__((packed)) AES_OPS;

typedef enum {
	AES_KEY_128 = 0,
	AES_KEY_192 = 1,
	AES_KEY_256 = 2,
} __attribute__((packed)) AES_KEY_SZ;

typedef enum {
	AES_SW_KEY,
	AES_HW_KEY,
	AES_HW_WRAP_KEY,
	AES_RID_KEY,
	AES_CUSTOM_KEY
} __attribute__((packed)) AES_KEY_ID;

typedef struct {
	u8 config[AES_CFG_SZ];
} AES_CFG;

typedef struct {
	u32 size;
	u8 seed[SEJ_AES_MAX_KEY_SZ];
} AES_KEY_SEED;

enum cryptmode_t {
    SW_ENCRYPTED = 0,
    HW_ENCRYPTED = 1,
    HW_ENCRYPTED_5G = 2,
    UNLOCK = 3
};

struct SymKey {
    u32 *key;
    u8 key_len;
    u8 mode;
    u32 *iv;
    u8 iv_len;
};

typedef struct {
    u8 vector[16];
} AES_IV;

typedef struct {
    u32 length;

    AES_OPS encrypt;
    bool anti_clone;
    bool xor_en;
    bool legacy;

    AES_MODE mode;
    AES_KEY_ID key_id;
    AES_KEY_SZ key_sz;
    u8 reserved;

} sej_param_t;

/* Engine control */
u32 sej_set_otp(u32* otp);
void sej_clear_otp(void);
u32 sej_set_iv(AES_IV* iv);
u32 sej_set_custom_iv(AES_IV* iv, u32 size);
void sej_clear_custom_iv(void);
u32 sej_set_custom_key(u8* key, u32 size);
void sej_clear_custom_key(void);

int sej_do_aes(AES_OPS ops, u8* src, u8* dst, u32 size);
int sej_set_key(AES_KEY_ID id,AES_KEY_SZ key);
void sej_aes_kdf(bool hrk256);
void sej_aes_old_bk2c_key(void);

/* HW key */
void SEJ_V3_init(AES_OPS encrypt, const u32* iv);
void SEJ_V3_Run(volatile u32* p_src, u32 length, volatile u32* p_dst);
void SEJ_V3_Terminate(void);

u32 sej_set_mode(AES_MODE mode);
void sej_secinit_set_magic(void);

void sej_get_bootmode(u32* bootmode);

int sp_sej_enc(u8* buf, u8* out, sej_param_t desc);
int sp_sej_dec(u8* buf, u8* out, sej_param_t desc);

u32 sej_prng(u32* iv, u32* out);

void sej_set_base(uptr base);
uptr sej_get_base(void);
void sej_init(void);

#endif // SEJ_H
