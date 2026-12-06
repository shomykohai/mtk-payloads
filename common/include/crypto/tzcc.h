/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#pragma once

#include <types.h>
#include <crypto/tzcc/sbrom/sbrom.h>

void tzcc_set_base(uptr base);
uptr tzcc_get_base(void);
int tzcc_key_derive(const u8 *label, u32 label_len, const u8 *ctx, u32 ctx_len, u8 *out, u32 out_len);
