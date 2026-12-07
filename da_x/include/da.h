/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#ifndef DA_X_DA_H
#define DA_X_DA_H

#include <types.h>

typedef enum {
    STORAGE_UNKNOWN=0,
    STORAGE_EMMC=1,
    STORAGE_UFS=0x30,
} storage_type;

typedef struct {
    u32 tzcc_base;
    u32 da2_addr;
    u32 da2_size;
    u32 write_packet_size;
    u32 read_packet_size;
    storage_type storage;
    u32 usb_log;
} da_ctx_t;

typedef struct {
    u64 start;
    u64 length;
} address_range_t;

typedef struct {
    u32 start_sector;
    u32 sector_count;
} storage_range_t;

#define RPMB_WRITE_CHUNK 0x10000

extern volatile da_ctx_t g_da_ctx;

#endif //DA_X_DA_H
