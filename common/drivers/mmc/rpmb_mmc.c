/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <types.h>
#include <drivers/rpmb_mmc.h>
#include <drivers/mmc.h>
#include <drivers/rpmb.h>
#include <lib/crypto/hmac-sha256.h>
#include <drivers/timer.h>
#include <mmio.h>
#include <lib/libc.h>
#include <lib/debug.h>

#ifndef CONFIG_MMC_FALLBACK_BASE
#define CONFIG_MMC_FALLBACK_BASE 0x11230000
#endif

#define RPMB_DATA_BEG 228
#define RPMB_DATA_END (RPMB_DATA_BEG + RPMB_DATA_SZ)

#define RPMB_MAC_REG (RPMB_FRAME_SZ - RPMB_DATA_BEG)

#define RPMB_RESULT_GENERAL 1
#define RPMB_RESULT_NO_KEY  7

#define RPMB_MAX_READ_FRAMES  0x8000
#define RPMB_MAX_WRITE_FRAMES 32

#define RPMB_MULT_SZ     (128 * 1024)
#define RPMB_MAX_SECTORS 0x10000

static struct mmc_dev g_mmc;
static bool g_mmc_valid;
static bool g_rpmb_initialized;
static struct rpmb_backend g_backend;

__attribute__((
        aligned(MMC_DMA_ALIGN))) static struct rpmb_frame g_write_frames[RPMB_MAX_WRITE_FRAMES];

/* Newer mmcs will have an higher amount of frames a reliable write
 * can do at once.
 * However, on older ones this might not apply, so we scale it down
 * and cache it.
 */
static u32 g_max_write_frames = RPMB_MAX_WRITE_FRAMES;
static u16 g_last_result;
static u8 g_prev_part;
static u8 g_key_status = RPMB_KEY_UNKNOWN;

static int rpmb_mmc_check_range(u32 address, u32 blocks) {
    const u8 *ext_csd = g_mmc.ext_csd;
    u32 sectors       = RPMB_MAX_SECTORS;

    if (ext_csd)
        sectors = (u32)ext_csd[EXT_CSD_RPMB_SIZE_MULT] * (RPMB_MULT_SZ / RPMB_DATA_SZ);

    if (sectors > RPMB_MAX_SECTORS)
        sectors = RPMB_MAX_SECTORS;

    if (!blocks || blocks > sectors || address > sectors - blocks) {
        printf("[RPMB] %u sectors at %u, area is %u sectors\n", blocks, address, sectors);
        return -1;
    }

    return 0;
}

int rpmb_mmc_begin(u32 part) {
    UNUSED(part);

    g_prev_part = mmc_get_part(&g_mmc);

    return mmc_switch_part(&g_mmc, MMC_PART_RPMB);
}

int rpmb_mmc_end(u32 part) {
    UNUSED(part);

    return mmc_switch_part(&g_mmc, g_prev_part);
}

int rpmb_mmc_read_counter(struct mmc_dev *dev, struct rpmb_frame *frame) {
    int res;

    memset(frame, 0, sizeof(*frame));
    frame->req_resp = cpu_to_be16(RPMB_GET_WRITE_COUNTER);

    if ((res = mmc_rpmb_write_frames(dev, (u8 *)frame, 1, false)))
        return res;

    return mmc_rpmb_read_frames(dev, (u8 *)frame, 1);
}

int rpmb_mmc_read_result(struct mmc_dev *dev, struct rpmb_frame *frame) {
    int res;

    memset(frame, 0, sizeof(*frame));
    frame->req_resp = cpu_to_be16(RPMB_RESULT_READ);

    if ((res = mmc_rpmb_write_frames(dev, (u8 *)frame, 1, false)))
        return res;

    if ((res = mmc_rpmb_read_frames(dev, (u8 *)frame, 1)))
        return res;

    g_last_result = be16_to_cpu(frame->result);

    return g_last_result;
}

int rpmb_mmc_init(u32 part, u8 *rpmb_key) {
    UNUSED(part);

    struct rpmb_frame frame __attribute__((aligned(MMC_DMA_ALIGN)));
    u8 mac[HMAC_SHA256_DIGEST_SIZE];
    u16 result;
    u32 counter;
    int res;
    u8 prev = mmc_get_part(&g_mmc);

    if ((res = mmc_switch_part(&g_mmc, MMC_PART_RPMB)))
        return res;

    if ((res = rpmb_mmc_read_counter(&g_mmc, &frame)))
        goto out;

    counter = be32_to_cpu(frame.wr_cnt);
    result  = be16_to_cpu(frame.result);

    g_last_result = result;

    printf("[RPMB] write counter = %u\n", counter);

    if (result == RPMB_RESULT_NO_KEY) {
        g_key_status = RPMB_KEY_NOT_PROGRAMMED;
        printf("[RPMB] key not programmed\n");
        res = -RPMB_RESULT_NO_KEY;
        goto out;
    }

    if (result) {
        printf("[RPMB] unexpected result to a write counter read: 0x%04x\n", result);
        res = -(int)result;
        goto out;
    }

    hmac_sha256(mac, frame.data, RPMB_MAC_REG, rpmb_key, RPMB_KEY_SZ);
    res          = memcmp(mac, frame.key_mac, sizeof(mac)) ? -1 : 0;
    g_key_status = res ? RPMB_KEY_MISMATCH : RPMB_KEY_VERIFIED;

    if (res)
        printf("[RPMB] key verify FAIL\n");

    g_rpmb_initialized = res == 0;

out:
    mmc_switch_part(&g_mmc, prev);
    return res;
}

int rpmb_mmc_read(u32 part, u32 address, u8 *data) {
    UNUSED(part);

    struct rpmb_frame frame __attribute__((aligned(MMC_DMA_ALIGN)));
    int res;
    u8 prev = mmc_get_part(&g_mmc);

    if ((res = rpmb_mmc_check_range(address, 1)))
        return res;

    if ((res = mmc_switch_part(&g_mmc, MMC_PART_RPMB)))
        return res;

    memset(&frame, 0, sizeof(frame));
    frame.addr     = cpu_to_be16((u16)address);
    frame.req_resp = cpu_to_be16(RPMB_READ_DATA);

    if ((res = mmc_rpmb_write_frames(&g_mmc, (u8 *)&frame, 1, false)))
        goto out;
    if ((res = mmc_rpmb_read_frames(&g_mmc, (u8 *)&frame, 1)))
        goto out;

    res           = be16_to_cpu(frame.result);
    g_last_result = (u16)res;

    if (!res)
        memcpy(data, frame.data, RPMB_DATA_SZ);

out:
    mmc_switch_part(&g_mmc, prev);
    return res;
}

static int rpmb_mmc_read_data_frames(struct mmc_dev *dev, u8 *out_data, u32 frames) {
    u32 total = frames * RPMB_FRAME_SZ;
    u32 left  = total;
    u32 pos   = 0;
    u32 start, limit;
    int ret = 0;

    if (mmc_set_block_count(dev, frames, false))
        return -1;

    msdc_write32(dev, SDC_BLK_NUM, frames);

    msdc_use_fifo(dev);

    if (msdc_cmd(dev, MMC_READ_MULTIPLE_BLOCK, 0, MMC_RSP_R1, SDC_DTYP_MULTI, false, NULL)) {
        msdc_restore_mode(dev);
        return -1;
    }

    start = timer_get_tick();
    limit = timer_time2tick_us(msdc_timeout_us(left));

    while (left) {
        u32 ints = msdc_read32(dev, MSDC_INT);
        u32 avail, chunk;

        if (ints & (MSDC_INT_DATTMO | MSDC_INT_DATCRCERR)) {
            printf("[RPMB] read %s (ints=0x%08x) left=%u\n",
                   ints & MSDC_INT_DATTMO ? "timeout" : "crc error", ints, left);
            msdc_reset(dev);
            ret = -1;
            break;
        }

        avail = msdc_fifo_rx_bytes(dev);

        if (avail < 4) {
            if (timer_timeout_tick(start, limit)) {
                printf("[RPMB] read stalled left=%u\n", left);
                msdc_reset(dev);
                ret = -1;
                break;
            }

            continue;
        }

        chunk = pos < RPMB_DATA_BEG   ? RPMB_DATA_BEG - pos
                : pos < RPMB_DATA_END ? RPMB_DATA_END - pos
                                      : RPMB_FRAME_SZ - pos;

        if (chunk > avail)
            chunk = avail;

        if (chunk > left)
            chunk = left;

        chunk &= ~3u;

        if (pos >= RPMB_DATA_BEG && pos < RPMB_DATA_END) {
            msdc_fifo_read(dev, out_data, chunk);
            out_data += chunk;
        } else {
            msdc_fifo_skip(dev, chunk);
        }

        pos = (pos + chunk) % RPMB_FRAME_SZ;
        left -= chunk;
    }

    if (!ret)
        ret = msdc_wait_xfer(dev, total);

    msdc_restore_mode(dev);

    return ret;
}

int rpmb_mmc_read_blocks(u32 part, u32 address, u32 blocks, u8 *data) {
    UNUSED(part);

    struct rpmb_frame frame __attribute__((aligned(MMC_DMA_ALIGN)));
    int res;
    u8 prev = mmc_get_part(&g_mmc);

    if ((res = rpmb_mmc_check_range(address, blocks)))
        return res;

    if ((res = mmc_switch_part(&g_mmc, MMC_PART_RPMB)))
        return res;

    for (u32 i = 0; i < blocks; i += RPMB_MAX_READ_FRAMES) {
        u32 frames = blocks - i;

        if (frames > RPMB_MAX_READ_FRAMES)
            frames = RPMB_MAX_READ_FRAMES;

        memset(&frame, 0, sizeof(frame));
        frame.addr     = cpu_to_be16((u16)(address + i));
        frame.req_resp = cpu_to_be16(RPMB_READ_DATA);

        if ((res = mmc_rpmb_write_frames(&g_mmc, (u8 *)&frame, 1, false)))
            goto out;

        if ((res = rpmb_mmc_read_data_frames(&g_mmc, data + i * RPMB_DATA_SZ, frames)))
            goto out;
    }

out:
    mmc_switch_part(&g_mmc, prev);
    return res;
}

int rpmb_mmc_write(u32 part, u32 address, u8 *data, const u8 *rpmb_key) {
    UNUSED(part);

    struct rpmb_frame frame __attribute__((aligned(MMC_DMA_ALIGN)));
    int res;
    u8 prev = mmc_get_part(&g_mmc);

    if ((res = rpmb_mmc_check_range(address, 1)))
        return res;

    if ((res = mmc_switch_part(&g_mmc, MMC_PART_RPMB)))
        return res;

    if ((res = rpmb_mmc_read_counter(&g_mmc, &frame)))
        goto out;

    frame.addr     = cpu_to_be16((u16)address);
    frame.blk_cnt  = cpu_to_be16(1);
    frame.result   = 0;
    frame.req_resp = cpu_to_be16(RPMB_WRITE_DATA);
    memcpy(frame.data, data, RPMB_DATA_SZ);

    hmac_sha256(frame.key_mac, frame.data, RPMB_MAC_REG, rpmb_key, RPMB_KEY_SZ);

    if ((res = mmc_rpmb_write_frames(&g_mmc, (u8 *)&frame, 1, true)))
        goto out;

    if ((res = mmc_wait_ready(&g_mmc)))
        goto out;

    res = rpmb_mmc_read_result(&g_mmc, &frame);

out:
    mmc_switch_part(&g_mmc, prev);
    return res;
}

int rpmb_mmc_write_blocks(u32 part, u32 address, u32 blocks, u8 *data, const u8 *rpmb_key) {
    UNUSED(part);

    struct rpmb_frame frame __attribute__((aligned(MMC_DMA_ALIGN)));
    u32 max_frames = g_max_write_frames;
    u32 wr_cnt;
    u32 start;
    u32 took_us;
    u32 done = 0;
    int res;
    u8 prev = mmc_get_part(&g_mmc);

    if ((res = rpmb_mmc_check_range(address, blocks)))
        return res;

    if ((res = mmc_switch_part(&g_mmc, MMC_PART_RPMB)))
        return res;

    if ((res = rpmb_mmc_read_counter(&g_mmc, &frame)))
        goto out;

    wr_cnt = be32_to_cpu(frame.wr_cnt);
    start  = timer_get_tick();

    while (done < blocks) {
        u32 frames      = blocks - done;
        u16 req_resp_be = cpu_to_be16(RPMB_WRITE_DATA);
        u16 addr_be     = cpu_to_be16((u16)(address + done));
        u32 wr_cnt_be   = cpu_to_be32(wr_cnt);
        const u8 *src   = data + done * RPMB_DATA_SZ;
        u16 frames_be;
        hmac_sha256_t hmac;

        if (frames > max_frames)
            frames = max_frames;

        frames_be = cpu_to_be16((u16)frames);

        hmac_sha256_init(&hmac, rpmb_key, RPMB_KEY_SZ);
        memset(g_write_frames, 0, frames * sizeof(g_write_frames[0]));

        for (u32 i = 0; i < frames; i++) {
            struct rpmb_frame *dst = &g_write_frames[i];

            dst->req_resp = req_resp_be;
            dst->blk_cnt  = frames_be;
            dst->addr     = addr_be;
            dst->wr_cnt   = wr_cnt_be;
            memcpy(dst->data, src + i * RPMB_DATA_SZ, RPMB_DATA_SZ);

            hmac_sha256_update(&hmac, (const u8 *)dst + RPMB_DATA_BEG, RPMB_MAC_REG);
        }

        hmac_sha256_final(&hmac, g_write_frames[frames - 1].key_mac);

        if ((res = mmc_rpmb_write_frames(&g_mmc, (u8 *)g_write_frames, frames, true)))
            goto out;

        if ((res = mmc_wait_ready(&g_mmc)))
            goto out;

        res = rpmb_mmc_read_result(&g_mmc, &frame);

        if (res == RPMB_RESULT_GENERAL && frames > 1) {
            max_frames         = frames / 2;
            g_max_write_frames = max_frames;

            printf("[RPMB] refused %u frames in one write, trying %u\n", frames, max_frames);

            if ((res = rpmb_mmc_read_counter(&g_mmc, &frame)))
                goto out;

            wr_cnt = be32_to_cpu(frame.wr_cnt);
            continue;
        }

        if (res)
            goto out;

        wr_cnt++;
        done += frames;
    }

    took_us = timer_tick2time_us(timer_get_tick() - start);

    mmc_dbg("[RPMB] wrote %u sectors in %uus, %u frames per write, new counter: %u\n", blocks,
            took_us, max_frames, wr_cnt);

out:
    mmc_switch_part(&g_mmc, prev);
    return res;
}

int rpmb_mmc_program_key(u32 part, const u8 *rpmb_key) {
    UNUSED(part);

    struct rpmb_frame frame __attribute__((aligned(MMC_DMA_ALIGN)));
    int res;
    u8 prev = mmc_get_part(&g_mmc);

    if (!g_mmc_valid)
        return -1;

    if ((res = mmc_switch_part(&g_mmc, MMC_PART_RPMB)))
        return res;

    memset(&frame, 0, sizeof(frame));
    frame.req_resp = cpu_to_be16(RPMB_PROGRAM_KEY);
    memcpy(frame.key_mac, rpmb_key, RPMB_KEY_SZ);

    if ((res = mmc_rpmb_write_frames(&g_mmc, (u8 *)&frame, 1, true)))
        goto out;

    if ((res = mmc_wait_ready(&g_mmc)))
        goto out;

    res = rpmb_mmc_read_result(&g_mmc, &frame);

    if (res)
        printf("[RPMB] key programming failed with %d\n", res);
    else
        g_key_status = RPMB_KEY_PROGRAMMED;

out:
    mmc_switch_part(&g_mmc, prev);
    return res;
}

int rpmb_mmc_get_write_counter(u32 part, u32 *counter) {
    struct rpmb_frame frame __attribute__((aligned(MMC_DMA_ALIGN)));
    int res;
    u8 prev = mmc_get_part(&g_mmc);

    UNUSED(part);

    if ((res = mmc_switch_part(&g_mmc, MMC_PART_RPMB)))
        return res;

    if (!(res = rpmb_mmc_read_counter(&g_mmc, &frame)))
        *counter = be32_to_cpu(frame.wr_cnt);

    mmc_switch_part(&g_mmc, prev);

    return res;
}

int rpmb_mmc_get_info(struct rpmb_info *out) {
    const u8 *ext_csd = g_mmc.ext_csd;

    if (!g_mmc_valid)
        return -1;

    memset(out, 0, sizeof(*out));

    out->spec_version   = ext_csd ? ext_csd[EXT_CSD_REV] : 0;
    out->block_size     = RPMB_DATA_SZ;
    out->rw_size_frames = g_max_write_frames;
    out->region_count   = 1;
    out->last_result    = g_last_result;

    if (ext_csd)
        out->total_size = (u64)ext_csd[EXT_CSD_RPMB_SIZE_MULT] * RPMB_MULT_SZ;

    out->region[0].size       = out->total_size;
    out->region[0].key_status = g_key_status;

    return rpmb_mmc_get_write_counter(0, &out->region[0].write_counter);
}

bool rpmb_mmc_is_initialized(u32 part) {
    UNUSED(part);

    return g_rpmb_initialized;
}

static void rpmb_mmc_register(void) {
    g_backend.init              = rpmb_mmc_init;
    g_backend.is_initialized    = rpmb_mmc_is_initialized;
    g_backend.read_frame        = rpmb_mmc_read;
    g_backend.read_blocks       = rpmb_mmc_read_blocks;
    g_backend.write_frame       = rpmb_mmc_write;
    g_backend.write_blocks      = rpmb_mmc_write_blocks;
    g_backend.program_key       = rpmb_mmc_program_key;
    g_backend.get_write_counter = rpmb_mmc_get_write_counter;
    g_backend.get_info          = rpmb_mmc_get_info;
    g_backend.begin             = rpmb_mmc_begin;
    g_backend.end               = rpmb_mmc_end;

    g_max_write_frames = RPMB_MAX_WRITE_FRAMES;
    g_last_result      = 0;
    g_key_status       = RPMB_KEY_UNKNOWN;
    g_mmc_valid        = true;

    rpmb_set_backend(&g_backend);
}

struct mmc_dev *rpmb_mmc_get_dev(void) {
    return g_mmc_valid ? &g_mmc : NULL;
}

int rpmb_mmc_setup_dev(struct mmc_dev *dev) {
    if (!dev)
        return -1;

    if (dev != &g_mmc)
        mmc_dev_copy(&g_mmc, dev);
    rpmb_mmc_register();

    return 0;
}

int rpmb_mmc_setup(void *(*mmc_get_card)(int id)) {
    int res = -1;

    if (mmc_get_card) {
        void *card = mmc_get_card(0);

        if (card)
            res = mmc_attach_card(&g_mmc, card);
    }

    if (res)
        res = mmc_init(&g_mmc, CONFIG_MMC_FALLBACK_BASE, MMC_INIT_ATTACH);

    if (res) {
        printf("[RPMB] no eMMC to attach to\n");
        return res;
    }

    rpmb_mmc_register();

    return 0;
}
