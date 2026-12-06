/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <drivers/rpmb.h>

extern void *memcpy(void *dst, const void *src, unsigned long n);

static const struct rpmb_backend *g_be;
static u8 g_key[MAX_RPMB_PARTS][RPMB_KEY_SZ];

void rpmb_set_backend(const struct rpmb_backend *be) {
    g_be = be;
}

u8 *rpmb_get_key(u32 part) {
    if (part >= MAX_RPMB_PARTS)
        part = 0;

    return g_key[part];
}

void rpmb_set_key(u32 part, const u8 *key) {
    if (part >= MAX_RPMB_PARTS)
        part = 0;

    memcpy(g_key[part], key, RPMB_KEY_SZ);
}

bool rpmb_is_initialized(u32 part) {
    if (!g_be || !g_be->init)
        return false;

    if (part >= MAX_RPMB_PARTS)
        part = 0;

    return g_be->is_initialized ? g_be->is_initialized(part) : false;
}

int rpmb_init(u32 part) {
    if (!g_be || !g_be->init)
        return -1;

    if (part >= MAX_RPMB_PARTS)
        part = 0;

    return g_be->init(part, g_key[part]);
}

int rpmb_read(u32 part, u32 address, u8 *data) {
    if (!g_be || !g_be->read_frame)
        return -1;
    return g_be->read_frame(part, address, data);
}

int rpmb_read_blocks(u32 part, u32 address, u32 blocks, u8 *data) {
    if (!g_be || !g_be->read_blocks)
        return -1;
    return g_be->read_blocks(part, address, blocks, data);
}

int rpmb_write(u32 part, u32 address, u8 *data) {
    if (!g_be || !g_be->write_frame)
        return -1;

    if (part >= MAX_RPMB_PARTS)
        part = 0;

    return g_be->write_frame(part, address, data, g_key[part]);
}

int rpmb_write_blocks(u32 part, u32 address, u32 blocks, u8 *data) {
    if (!g_be || !g_be->write_blocks)
        return -1;

    if (part >= MAX_RPMB_PARTS)
        part = 0;

    return g_be->write_blocks(part, address, blocks, data, g_key[part]);
}

int rpmb_program_key(u32 part) {
    if (!g_be || !g_be->program_key)
        return -1;

    if (part >= MAX_RPMB_PARTS)
        part = 0;

    return g_be->program_key(part, g_key[part]);
}

int rpmb_get_write_counter(u32 part, u32 *counter) {
    if (!g_be || !g_be->get_write_counter)
        return -1;

    if (part >= MAX_RPMB_PARTS)
        part = 0;

    return g_be->get_write_counter(part, counter);
}

int rpmb_begin(u32 part) {
    if (!g_be || !g_be->begin)
        return 0;

    if (part >= MAX_RPMB_PARTS)
        part = 0;

    return g_be->begin(part);
}

int rpmb_end(u32 part) {
    if (!g_be || !g_be->end)
        return 0;

    if (part >= MAX_RPMB_PARTS)
        part = 0;

    return g_be->end(part);
}

int rpmb_get_info(struct rpmb_info *out) {
    if (!g_be || !g_be->get_info)
        return -1;

    return g_be->get_info(out);
}

int rpmb_read_stream_cb(u64 offset, u8 *data, u32 length, void *ctx) {
    struct rpmb_stream_ctx *rctx = (struct rpmb_stream_ctx *)ctx;
    u32 sector_offset       = (u32)(offset / RPMB_DATA_SZ);
    u32 blocks              = length / RPMB_DATA_SZ;
    int res;

    if (!length)
        return rpmb_end(rctx->rpmb_part);

    if (!offset && (res = rpmb_begin(rctx->rpmb_part)))
        return res;

    return rpmb_read_blocks(rctx->rpmb_part, rctx->start_sector + sector_offset, blocks, data);
}

int rpmb_write_stream_cb(u64 offset, u8 *data, u32 length, void *ctx) {
    struct rpmb_stream_ctx *rctx = (struct rpmb_stream_ctx *)ctx;
    u32 sector_offset       = (u32)(offset / RPMB_DATA_SZ);
    u32 blocks              = length / RPMB_DATA_SZ;
    int res;

    if (!length)
        return rpmb_end(rctx->rpmb_part);

    if (!offset && (res = rpmb_begin(rctx->rpmb_part)))
        return res;

    return rpmb_write_blocks(rctx->rpmb_part, rctx->start_sector + sector_offset, blocks, data);
}
