#pragma once

#include <types.h>
#include <crypto/tzcc/sbrom/sbrom.h>

void set_tzcc_base(uptr base);
uptr get_tzcc_base(void);
int tzcc_key_derive(const u8 *label, u32 label_len, const u8 *ctx, u32 ctx_len, u8 *out, u32 out_len);
