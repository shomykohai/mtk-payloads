/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <types.h>
#include <drivers/mmc.h>
#include <mmio.h>
#include <drivers/timer.h>
#include <lib/libc.h>
#include <lib/debug.h>
#if CONFIG_MMC_RPMB
#include <drivers/rpmb_mmc.h>
#endif

/* I bricked my EXT_CSD too much */
#define DEFAULT_PART_CFG \
    (EXT_CSD_BOOT_ACK | FIELD_PREP(EXT_CSD_BOOT_PART, MMC_PART_BOOT0) | MMC_PART_USER)

#define MMC_RCA_DEFAULT 1

#define MMC_CKDIV_IDENT  0xFF
#define MMC_CKDIV_HS     2
#define MMC_CKDIV_LEGACY 4

#define MMC_OP_COND_TRIES    1000
#define MMC_OP_COND_RETRY_MS 1

#define MMC_READY_TRIES    5000
#define MMC_READY_RETRY_MS 1

/* Attach only, to find base from DA card struct*/
#define MMC_HOST_SCAN_WORDS 64

static int mmc_read_data(struct mmc_dev *dev, u32 opcode, u32 arg, u32 dtype, void *buf, u32 sz) {
    bool dma = dev->xfer_mode != MMC_XFER_PIO && msdc_dma_usable(dev, buf, sz);
    int err;

    if (dma && msdc_dma_setup(dev, buf, sz, MMC_READ))
        dma = false;

    if (!dma)
        msdc_use_fifo(dev);

    err = msdc_cmd(dev, opcode, arg, MMC_RSP_R1, dtype, false, NULL);
    if (err != MMC_ERR_NONE) {
        if (dma)
            msdc_dma_cancel(dev);
        else
            msdc_restore_mode(dev);

        return err;
    }

    if (dma)
        return msdc_dma_finish(dev, buf, sz, MMC_READ);

    err = msdc_pio_read(dev, buf, sz);
    msdc_restore_mode(dev);

    return err;
}

static int mmc_write_data(struct mmc_dev *dev, u32 opcode, u32 arg, u32 dtype, const void *buf,
                          u32 sz) {
    bool dma = dev->xfer_mode != MMC_XFER_PIO && msdc_dma_usable(dev, buf, sz);
    int err;

    if (dma && msdc_dma_setup(dev, buf, sz, MMC_WRITE))
        dma = false;

    if (!dma)
        msdc_use_fifo(dev);

    err = msdc_cmd(dev, opcode, arg, MMC_RSP_R1, dtype, true, NULL);
    if (err != MMC_ERR_NONE) {
        if (dma)
            msdc_dma_cancel(dev);
        else
            msdc_restore_mode(dev);

        return err;
    }

    if (dma)
        return msdc_dma_finish(dev, NULL, sz, MMC_WRITE);

    err = msdc_pio_write(dev, buf, sz);
    msdc_restore_mode(dev);

    return err;
}

int mmc_go_idle(struct mmc_dev *dev) {
    return msdc_cmd(dev, MMC_GO_IDLE_STATE, 0, MMC_RSP_NONE, SDC_DTYP_NONE, false, NULL);
}

int mmc_send_op_cond(struct mmc_dev *dev, u32 ocr, u32 *rocr) {
    return msdc_cmd(dev, MMC_SEND_OP_COND, ocr, MMC_RSP_R3, SDC_DTYP_NONE, false, rocr);
}

int mmc_all_send_cid(struct mmc_dev *dev, u32 *cid) {
    return msdc_cmd(dev, MMC_ALL_SEND_CID, 0, MMC_RSP_R2, SDC_DTYP_NONE, false, cid);
}

int mmc_set_relative_addr(struct mmc_dev *dev, u32 rca) {
    int err;

    err = msdc_cmd(dev, MMC_SET_RELATIVE_ADDR, rca << 16, MMC_RSP_R1, SDC_DTYP_NONE, false, NULL);
    if (err != MMC_ERR_NONE)
        return err;

    dev->rca = rca;

    return MMC_ERR_NONE;
}

int mmc_switch(struct mmc_dev *dev, u8 index, u8 value) {
    u32 arg = MMC_SWITCH_ARG(index, value);
    int err;

    err = msdc_cmd(dev, MMC_SWITCH, arg, MMC_RSP_R1B, SDC_DTYP_NONE, false, NULL);
    if (err != MMC_ERR_NONE)
        return err;

    return mmc_wait_ready(dev);
}

int mmc_select_card(struct mmc_dev *dev, u32 rca) {
    /* If RCA is 0, we get no reply back */
    u32 resp = rca ? MMC_RSP_R1B : MMC_RSP_NONE;

    return msdc_cmd(dev, MMC_SELECT_CARD, rca << 16, resp, SDC_DTYP_NONE, false, NULL);
}

int mmc_send_ext_csd(struct mmc_dev *dev) {
    u8 *ext_csd = dev->ext_csd_local;
    u32 sectors;
    int err;

    msdc_write32(dev, SDC_BLK_NUM, 1);

    err = mmc_read_data(dev, MMC_SEND_EXT_CSD, 0, SDC_DTYP_SINGLE, ext_csd, MMC_BLOCK_SZ);
    if (err != MMC_ERR_NONE)
        return err;

    memcpy(&sectors, &ext_csd[EXT_CSD_SEC_CNT], sizeof(sectors));
    dev->sectors = le32_to_cpu(sectors);

    return MMC_ERR_NONE;
}

static int mmc_send_in_standby(struct mmc_dev *dev, u32 opcode, u32 *resp) {
    u32 status;
    u32 state;
    int err;

    err = mmc_send_status(dev, &status);
    if (err != MMC_ERR_NONE)
        return err;

    state = R1_STATE(status);

    if (state == R1_STATE_STBY)
        return msdc_cmd(dev, opcode, dev->rca << 16, MMC_RSP_R2, SDC_DTYP_NONE, false, resp);

    if (state != R1_STATE_TRAN) {
        printf("[MMC] cmd%u bad state state=%u\n", opcode, state);
        return MMC_ERR_INVALID;
    }

    err = mmc_select_card(dev, 0);
    if (err != MMC_ERR_NONE)
        return err;

    err = msdc_cmd(dev, opcode, dev->rca << 16, MMC_RSP_R2, SDC_DTYP_NONE, false, resp);

    if (mmc_select_card(dev, dev->rca) || mmc_wait_ready(dev))
        err = MMC_ERR_BUSY;

    return err;
}

int mmc_send_csd(struct mmc_dev *dev, u32 *csd) {
    return mmc_send_in_standby(dev, MMC_SEND_CSD, csd);
}

int mmc_send_cid(struct mmc_dev *dev, u32 *cid) {
    return mmc_send_in_standby(dev, MMC_SEND_CID, cid);
}

int mmc_send_status(struct mmc_dev *dev, u32 *status) {
    return msdc_cmd(dev, MMC_SEND_STATUS, dev->rca << 16, MMC_RSP_R1, SDC_DTYP_NONE, false, status);
}

int mmc_set_blocklen(struct mmc_dev *dev, u32 len) {
    int err;

    err = msdc_cmd(dev, MMC_SET_BLOCKLEN, len, MMC_RSP_R1, SDC_DTYP_NONE, false, NULL);
    if (err != MMC_ERR_NONE)
        return err;

    dev->blklen = len;

    return MMC_ERR_NONE;
}

int mmc_set_block_count(struct mmc_dev *dev, u32 blocks, bool reliable) {
    u32 arg = blocks;

    if (reliable)
        arg |= CMD23_RELIABLE_WRITE;

    msdc_write32(dev, SDC_BLK_NUM, blocks);

    return msdc_cmd(dev, MMC_SET_BLOCK_COUNT, arg, MMC_RSP_R1, SDC_DTYP_NONE, false, NULL);
}

int mmc_wait_ready(struct mmc_dev *dev) {
    u32 status = 0;
    int err;

    for (int i = 0; i < MMC_READY_TRIES; i++) {
        err = mmc_send_status(dev, &status);
        if (err != MMC_ERR_NONE)
            return err;

        if (R1_STATE(status) == R1_STATE_TRAN)
            return MMC_ERR_NONE;

        mdelay(MMC_READY_RETRY_MS);
    }

    printf("[MMC] card not ready state=%u\n", R1_STATE(status));

    return MMC_ERR_TIMEOUT;
}

u8 mmc_get_part(struct mmc_dev *dev) {
    u8 cfg = dev->ext_csd ? dev->ext_csd[EXT_CSD_PART_CONFIG] : DEFAULT_PART_CFG;

    return cfg & EXT_CSD_PART_ACCESS;
}

int mmc_switch_part(struct mmc_dev *dev, u8 part) {
    u8 cur  = dev->ext_csd ? dev->ext_csd[EXT_CSD_PART_CONFIG] : DEFAULT_PART_CFG;
    u8 want = (cur & ~EXT_CSD_PART_ACCESS) | (part & EXT_CSD_PART_ACCESS);
    int err;

    if (cur == want)
        return MMC_ERR_NONE;

    err = mmc_switch(dev, EXT_CSD_PART_CONFIG, want);

    if (!err && dev->ext_csd)
        dev->ext_csd[EXT_CSD_PART_CONFIG] = want;

    return err;
}

int mmc_read_block(struct mmc_dev *dev, u32 blk, void *buf) {
    msdc_write32(dev, SDC_BLK_NUM, 1);

    return mmc_read_data(dev, MMC_READ_SINGLE_BLOCK, blk, SDC_DTYP_SINGLE, buf, MMC_BLOCK_SZ);
}

int mmc_write_block(struct mmc_dev *dev, u32 blk, const void *buf) {
    int err;

    msdc_write32(dev, SDC_BLK_NUM, 1);

    err = mmc_write_data(dev, MMC_WRITE_BLOCK, blk, SDC_DTYP_SINGLE, buf, MMC_BLOCK_SZ);
    if (err != MMC_ERR_NONE)
        return err;

    return mmc_wait_ready(dev);
}

int mmc_read_blocks(struct mmc_dev *dev, u32 blk, void *buf, u32 count) {
    u32 sz = MMC_BLOCK_SZ * count;
    int err;

    if (count == 0)
        return MMC_ERR_NONE;

    if (count == 1)
        return mmc_read_block(dev, blk, buf);

    err = mmc_set_block_count(dev, count, false);
    if (err != MMC_ERR_NONE)
        return err;

    msdc_write32(dev, SDC_BLK_NUM, count);

    return mmc_read_data(dev, MMC_READ_MULTIPLE_BLOCK, blk, SDC_DTYP_MULTI, buf, sz);
}

int mmc_write_blocks(struct mmc_dev *dev, u32 blk, const void *buf, u32 count) {
    u32 sz = MMC_BLOCK_SZ * count;
    int err;

    if (count == 0)
        return MMC_ERR_NONE;

    if (count == 1)
        return mmc_write_block(dev, blk, buf);

    err = mmc_set_block_count(dev, count, false);
    if (err != MMC_ERR_NONE)
        return err;

    msdc_write32(dev, SDC_BLK_NUM, count);

    err = mmc_write_data(dev, MMC_WRITE_MULTIPLE_BLOCK, blk, SDC_DTYP_MULTI, buf, sz);
    if (err != MMC_ERR_NONE)
        return err;

    return mmc_wait_ready(dev);
}

int mmc_rpmb_write_frames(struct mmc_dev *dev, const u8 *frames, u32 count, bool reliable) {
    u32 sz = MMC_BLOCK_SZ * count;
    int err;

    err = mmc_set_block_count(dev, count, reliable);
    if (err != MMC_ERR_NONE)
        return err;

    msdc_write32(dev, SDC_BLK_NUM, count);

    return mmc_write_data(dev, MMC_WRITE_MULTIPLE_BLOCK, 0, SDC_DTYP_MULTI, frames, sz);
}

int mmc_rpmb_read_frames(struct mmc_dev *dev, u8 *frames, u32 count) {
    u32 sz = MMC_BLOCK_SZ * count;
    int err;

    err = mmc_set_block_count(dev, count, false);
    if (err != MMC_ERR_NONE)
        return err;

    msdc_write32(dev, SDC_BLK_NUM, count);

    return mmc_read_data(dev, MMC_READ_MULTIPLE_BLOCK, 0, SDC_DTYP_MULTI, frames, sz);
}

static uptr mmc_find_base(void *da_host) {
    u32 *words = da_host;

    if (!words)
        return 0;

    for (int i = 0; i < MMC_HOST_SCAN_WORDS; i++) {
        u32 top = words[i] & 0xFF000000u;

        if (top == 0x11000000u || top == 0xC1000000u) {
            printf("[MMC] base 0x%08x\n", words[i]);
            return words[i];
        }
    }

    return 0;
}

void mmc_dev_copy(struct mmc_dev *dst, const struct mmc_dev *src) {
    memcpy(dst, src, sizeof(*dst));

    dst->ext_csd = src->ext_csd == src->ext_csd_local ? dst->ext_csd_local : NULL;
}

static void mmc_set_defaults(struct mmc_dev *dev, uptr base) {
    memset(dev, 0, sizeof(*dev));

    dev->base    = base;
    dev->rca     = MMC_RCA_DEFAULT;
    dev->blklen  = MMC_BLOCK_SZ;
    dev->ext_csd = dev->ext_csd_local;
}

static int mmc_load_ext_csd(struct mmc_dev *dev, u32 flags) {
    u8 *ext_csd = dev->ext_csd_local;
    int err;

    if (flags & MMC_INIT_NO_EXT_CSD) {
        dev->ext_csd = NULL;
        return MMC_ERR_NONE;
    }

    memset(ext_csd, 0, sizeof(dev->ext_csd_local));

    err = mmc_send_ext_csd(dev);
    if (err != MMC_ERR_NONE) {
        printf("[MMC] ext_csd read failed, using default part_config 0x%02x\n", DEFAULT_PART_CFG);
        dev->ext_csd = NULL;
        return err;
    }

    printf("[MMC] ext_csd rev=%u sectors=%u part_config=0x%02x rpmb=%u KiB\n", ext_csd[EXT_CSD_REV],
           dev->sectors, ext_csd[EXT_CSD_PART_CONFIG], ext_csd[EXT_CSD_RPMB_SIZE_MULT] * 128);

    return MMC_ERR_NONE;
}

static int mmc_init_attached(struct mmc_dev *dev, u32 flags) {
    dev->attached = true;

    msdc_probe_state(dev);
    mmc_load_ext_csd(dev, flags);

    return MMC_ERR_NONE;
}

static int mmc_identify(struct mmc_dev *dev) {
    u32 cid[4];
    u32 csd[4];
    u32 ocr  = 0;
    u32 rocr = 0;
    int err;

    err = mmc_go_idle(dev);
    if (err != MMC_ERR_NONE)
        return err;

    mdelay(2);

    err = mmc_go_idle(dev);
    if (err != MMC_ERR_NONE)
        return err;

    mdelay(2);

    err = mmc_send_op_cond(dev, 0, &ocr);
    if (err != MMC_ERR_NONE)
        return err;

    printf("[MMC] card OCR 0x%08x\n", ocr);

    for (int i = 0; i < MMC_OP_COND_TRIES; i++) {
        u32 arg = (ocr & MMC_OCR_VOLTAGE_MASK) | MMC_OCR_ACCESS_SECTOR;

        err = mmc_send_op_cond(dev, arg, &rocr);
        if (err != MMC_ERR_NONE)
            return err;

        if (rocr & MMC_CARD_BUSY)
            break;

        mdelay(MMC_OP_COND_RETRY_MS);
    }

    if (!(rocr & MMC_CARD_BUSY)) {
        printf("[MMC] power up timeout (ocr=0x%08x)\n", rocr);
        return MMC_ERR_TIMEOUT;
    }

    printf("[MMC] card ready, OCR 0x%08x\n", rocr);

    err = mmc_all_send_cid(dev, cid);
    if (err != MMC_ERR_NONE)
        return err;

    printf("[MMC] cid %08x%08x%08x%08x\n", cid[0], cid[1], cid[2], cid[3]);

    err = mmc_set_relative_addr(dev, MMC_RCA_DEFAULT);
    if (err != MMC_ERR_NONE)
        return err;

    err = mmc_send_csd(dev, csd);
    if (err != MMC_ERR_NONE)
        return err;

    printf("[MMC] csd %08x%08x%08x%08x\n", csd[0], csd[1], csd[2], csd[3]);

    return mmc_select_card(dev, dev->rca);
}

static int mmc_switch_bus_width(struct mmc_dev *dev, u8 width) {
    u8 value;

    switch (width) {
        case 8:
            value = EXT_CSD_BUS_WIDTH_8;
            break;
        case 4:
            value = EXT_CSD_BUS_WIDTH_4;
            break;
        default:
            value = EXT_CSD_BUS_WIDTH_1;
            break;
    }

    if (width < dev->bus_width)
        msdc_set_bus_width(dev, width);

    if (mmc_switch(dev, EXT_CSD_BUS_WIDTH, value))
        return MMC_ERR_INVALID;

    msdc_set_bus_width(dev, width);

    return MMC_ERR_NONE;
}

static bool mmc_select_hs(struct mmc_dev *dev) {
    if (!(dev->ext_csd[EXT_CSD_DEVICE_TYPE] & EXT_CSD_HS_52))
        return false;

    if (mmc_switch(dev, EXT_CSD_HS_TIMING, EXT_CSD_TIMING_HS)) {
        printf("[MMC] the card did not switch to high speed.\n");
        return false;
    }

    return true;
}

static bool mmc_compare_ext_csds(struct mmc_dev *dev, u8 rev, u32 sectors) {
    if (mmc_send_ext_csd(dev))
        return false;

    return dev->ext_csd_local[EXT_CSD_REV] == rev && dev->sectors == sectors;
}

static void mmc_select_bus_width(struct mmc_dev *dev) {
    static const u8 widths[] = { 8, 4 };

    u32 sectors = dev->sectors;
    u8 rev      = dev->ext_csd[EXT_CSD_REV];

    for (u32 i = 0; i < ARRAY_SIZE(widths); i++) {
        if (mmc_switch_bus_width(dev, widths[i]))
            continue;

        if (mmc_compare_ext_csds(dev, rev, sectors))
            return;

        printf("[MMC] the %u bit bus read back wrong, trying smaller\n", widths[i]);
    }

    mmc_switch_bus_width(dev, 1);
    mmc_send_ext_csd(dev);
}

static int mmc_init_full(struct mmc_dev *dev, u32 flags) {
    bool high_speed = false;
    u32 saved_clk;
    u32 ckdiv;
    int err;

    msdc_init(dev);

    saved_clk = msdc_read32(dev, MSDC_CFG) & MSDC_CFG_CLK_MASK;
    msdc_set_clk(dev, FIELD_PREP(MSDC_CFG_CKDIV, MMC_CKDIV_IDENT));

    /* the card wants 74 clock cycles of idle before the first command */
    mdelay(5);

    err = mmc_identify(dev);
    if (err != MMC_ERR_NONE) {
        printf("[MMC] identify failed\n");
#if CONFIG_MMC_DEBUG
        msdc_dump_regs(dev);
#endif
        msdc_set_clk(dev, saved_clk);
        return err;
    }

    mmc_load_ext_csd(dev, flags);

    if (dev->ext_csd) {
        high_speed = mmc_select_hs(dev);
        mmc_select_bus_width(dev);
    }

    if (mmc_set_blocklen(dev, MMC_BLOCK_SZ))
        printf("[MMC] CMD16 failed, continuing with blklen %u\n", dev->blklen);

    ckdiv = high_speed ? MMC_CKDIV_HS : MMC_CKDIV_LEGACY;
    msdc_set_clk(dev, FIELD_PREP(MSDC_CFG_CKDIV, ckdiv));
    msdc_probe_state(dev);

    return MMC_ERR_NONE;
}

int mmc_init(struct mmc_dev *dev, uptr base, u32 flags) {
    int err = MMC_ERR_NONE;

    if (!base) {
        printf("[MMC] no controller base given\n");
        return MMC_ERR_INVALID;
    }

    mmc_set_defaults(dev, base);

    if (flags & MMC_INIT_FULL)
        err = mmc_init_full(dev, flags);
    else
        err = mmc_init_attached(dev, flags);

#if CONFIG_MMC_DEBUG
    if (!err)
        mmc_dump_card(dev);
#endif

#if CONFIG_MMC_RPMB
    if (!err)
        rpmb_mmc_setup_dev(dev);
#endif

    return err;
}

int mmc_attach_card(struct mmc_dev *dev, void *da_card) {
    struct mmc_card *card = da_card;
    uptr base;
    int err;

    if (!card) {
        printf("[MMC] no card structure to attach to\n");
        return MMC_ERR_INVALID;
    }

    base = mmc_find_base(card->host);

    if (!base) {
        printf("[MMC] no base in host structure\n");
        return MMC_ERR_INVALID;
    }

    mmc_set_defaults(dev, base);
    dev->rca = card->rca ? card->rca : MMC_RCA_DEFAULT;

    err = mmc_init_attached(dev, MMC_INIT_ATTACH);

#if CONFIG_MMC_DEBUG
    if (!err)
        mmc_dump_card(dev);
#endif

#if CONFIG_MMC_RPMB
    if (!err)
        rpmb_mmc_setup_dev(dev);
#endif

    return err;
}
