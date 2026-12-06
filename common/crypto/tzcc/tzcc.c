/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <lib/libc.h>
#include <crypto/tzcc.h>
#include <crypto/key_derive.h>

#ifndef CONFIG_TZCC_BASE
#define CONFIG_TZCC_BASE 0x10210000
#endif

static uptr tzcc_base = CONFIG_TZCC_BASE;

void tzcc_set_base(uptr base) {
    tzcc_base = base;
}

uptr tzcc_get_base(void) {
    return tzcc_base;
}

int tzcc_key_derive(const u8 *label, u32 label_len,
                    const u8 *ctx, u32 ctx_len,
                    u8 *out, u32 out_len)
{
    if (tzcc_base == 0)
        return -1;

    SBROM_ClockEnable();

    int status = SBROM_KeyDerivation(tzcc_base, ROOT_KEY,
                                     label, label_len,
                                     ctx, ctx_len,
                                     out, out_len);

    SBROM_ClockDisable();
    return status;
}
