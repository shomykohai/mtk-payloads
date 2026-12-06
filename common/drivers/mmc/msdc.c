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

#define MSDC_BUSY_TIMEOUT_US  20000
#define MSDC_CMD_TIMEOUT_US   1000000
#define MSDC_RESET_TIMEOUT_US 100000

u32 msdc_read32(struct mmc_dev *dev, u32 off) {
    return __raw_readl(MSDC_REG(dev, off));
}

void msdc_write32(struct mmc_dev *dev, u32 off, u32 val) {
    __raw_writel(val, MSDC_REG(dev, off));
}

void msdc_setbits32(struct mmc_dev *dev, u32 off, u32 set) {
    msdc_write32(dev, off, msdc_read32(dev, off) | set);
}

void msdc_clrbits32(struct mmc_dev *dev, u32 off, u32 clr) {
    msdc_write32(dev, off, msdc_read32(dev, off) & ~clr);
}

void msdc_clrsetbits32(struct mmc_dev *dev, u32 off, u32 clr, u32 set) {
    msdc_write32(dev, off, (msdc_read32(dev, off) & ~clr) | set);
}

void msdc_set_field(struct mmc_dev *dev, u32 off, u32 mask, u32 val) {
    msdc_clrsetbits32(dev, off, mask, FIELD_PREP(mask, val));
}

u32 msdc_get_field(struct mmc_dev *dev, u32 off, u32 mask) {
    return FIELD_GET(mask, msdc_read32(dev, off));
}

static const char *mmc_error_name(int err) {
    switch (err) {
        case MMC_ERR_NONE:
            return "ok";
        case MMC_ERR_TIMEOUT:
            return "timed out";
        case MMC_ERR_BADCRC:
            return "crc error";
        case MMC_ERR_BUSY:
            return "busy";
        default:
            return "invalid request";
    }
}

static u32 msdc_encode_bus_width(u8 width) {
    switch (width) {
        case 8:
            return SDC_BUSWIDTH_8;
        case 4:
            return SDC_BUSWIDTH_4;
        default:
            return SDC_BUSWIDTH_1;
    }
}

static u8 msdc_decode_bus_width(u32 code) {
    switch (code) {
        case SDC_BUSWIDTH_8:
            return 8;
        case SDC_BUSWIDTH_4:
            return 4;
        default:
            return 1;
    }
}

void msdc_reset(struct mmc_dev *dev) {
    u32 cfg;
    u32 fifocs;

    msdc_setbits32(dev, MSDC_CFG, MSDC_CFG_RST);

    if (timer_poll(MSDC_REG(dev, MSDC_CFG), cfg, !(cfg & MSDC_CFG_RST), MSDC_RESET_TIMEOUT_US))
        printf("[MMC] reset timeout (cfg=0x%08x)\n", cfg);

    /* flush fifo */
    msdc_setbits32(dev, MSDC_FIFOCS, MSDC_FIFOCS_CLR);

    if (timer_poll(MSDC_REG(dev, MSDC_FIFOCS), fifocs, !(fifocs & MSDC_FIFOCS_CLR),
                   MSDC_RESET_TIMEOUT_US))
        printf("[MMC] fifo flush timeout (fifocs=0x%08x)\n", fifocs);

    /* Clear all pending interrupts */
    msdc_write32(dev, MSDC_INT, msdc_read32(dev, MSDC_INT));
}

int msdc_set_clk(struct mmc_dev *dev, u32 clk_bits) {
    u32 cfg;

    msdc_clrsetbits32(dev, MSDC_CFG, MSDC_CFG_CLK_MASK, clk_bits & MSDC_CFG_CLK_MASK);
    msdc_setbits32(dev, MSDC_CFG, MSDC_CFG_CKPDN);

    if (timer_poll(MSDC_REG(dev, MSDC_CFG), cfg, cfg & MSDC_CFG_CKSTB, MSDC_RESET_TIMEOUT_US)) {
        printf("[MMC] clock unstable (cfg=0x%08x)\n", cfg);
        return MMC_ERR_TIMEOUT;
    }

    return MMC_ERR_NONE;
}

void msdc_set_bus_width(struct mmc_dev *dev, u8 width) {
    msdc_set_field(dev, SDC_CFG, SDC_CFG_BUSWIDTH, msdc_encode_bus_width(width));
    dev->bus_width = width;
}

void msdc_use_fifo(struct mmc_dev *dev) {
    msdc_setbits32(dev, MSDC_CFG, MSDC_CFG_PIO);
}

void msdc_use_dma(struct mmc_dev *dev) {
    msdc_clrbits32(dev, MSDC_CFG, MSDC_CFG_PIO);
}

/* Restore the controller back to the original mode (the one
 * before we attached)
 */
void msdc_restore_mode(struct mmc_dev *dev) {
    if (dev->saved_pio)
        msdc_setbits32(dev, MSDC_CFG, MSDC_CFG_PIO);
    else
        msdc_clrbits32(dev, MSDC_CFG, MSDC_CFG_PIO);
}

void msdc_set_xfer_mode(struct mmc_dev *dev, u8 mode) {
    dev->xfer_mode = mode;
}

void msdc_init(struct mmc_dev *dev) {
    msdc_write32(dev, MSDC_INTEN, 0);

    msdc_setbits32(dev, MSDC_CFG, MSDC_CFG_MODE | MSDC_CFG_PIO | MSDC_CFG_CKPDN);
    dev->saved_pio = true;
    dev->xfer_mode = MMC_XFER_PIO;

    msdc_reset(dev);

    msdc_clrbits32(dev, MSDC_PS, MSDC_PS_CDEN);

    msdc_clrbits32(dev, EMMC_CFG0, EMMC_CFG0_BOOTSUPP);

    msdc_setbits32(dev, SDC_CFG, SDC_CFG_SDIO);
    msdc_clrbits32(dev, SDC_CFG, SDC_CFG_SDIOIDE);

    msdc_set_bus_width(dev, 1);
    msdc_set_field(dev, SDC_CFG, SDC_CFG_DTOC, SDC_CFG_DTOC_MAX);
}

void msdc_probe_state(struct mmc_dev *dev) {
    u32 cfg      = msdc_read32(dev, MSDC_CFG);
    u32 dma_ctrl = msdc_read32(dev, MSDC_DMA_CTRL);
    u32 inten    = msdc_read32(dev, MSDC_INTEN);
    u32 ckdiv    = FIELD_GET(MSDC_CFG_CKDIV, cfg);

    dev->bus_width      = msdc_decode_bus_width(msdc_get_field(dev, SDC_CFG, SDC_CFG_BUSWIDTH));
    dev->saved_dma_ctrl = dma_ctrl;
    dev->saved_pio      = (cfg & MSDC_CFG_PIO) != 0;

    if (cfg & MSDC_CFG_PIO)
        dev->xfer_mode = MMC_XFER_PIO;
    else if (dma_ctrl & MSDC_DMA_CTRL_MODE)
        dev->xfer_mode = MMC_XFER_DMA_DESC;
    else
        dev->xfer_mode = MMC_XFER_DMA_BASIC;

    printf("[MMC] controller 0x%08" PRIxPTR " bus=%u mode=%u ckdiv=%u\n", dev->base, dev->bus_width,
           dev->xfer_mode, ckdiv);

    if (inten)
        printf("[MMC] interrupts already enabled (inten=0x%08x)\n", inten);
}

u32 msdc_fifo_rx_bytes(struct mmc_dev *dev) {
    return msdc_get_field(dev, MSDC_FIFOCS, MSDC_FIFOCS_RXCNT);
}

u32 msdc_fifo_tx_bytes(struct mmc_dev *dev) {
    return msdc_get_field(dev, MSDC_FIFOCS, MSDC_FIFOCS_TXCNT);
}

void msdc_fifo_read(struct mmc_dev *dev, u8 *buf, u32 len) {
    volatile u32 *port = (volatile u32 *)MSDC_REG(dev, MSDC_RXDATA);
    u32 words          = len / 4;

    if (((uptr)buf & 3) == 0) {
        u32 *dst = (u32 *)buf;

        while (words--)
            *dst++ = *port;

        return;
    }

    while (words--) {
        u32 val = *port;

        memcpy(buf, &val, sizeof(val));
        buf += sizeof(val);
    }
}

void msdc_fifo_write(struct mmc_dev *dev, const u8 *buf, u32 len) {
    volatile u32 *port = (volatile u32 *)MSDC_REG(dev, MSDC_TXDATA);
    u32 words          = len / 4;

    if (((uptr)buf & 3) == 0) {
        const u32 *src = (const u32 *)buf;

        while (words--)
            *port = *src++;

        return;
    }

    while (words--) {
        u32 val;

        memcpy(&val, buf, sizeof(val));
        *port = val;
        buf += sizeof(val);
    }
}

/* Consume the bytes from FIFO :D */
void msdc_fifo_skip(struct mmc_dev *dev, u32 len) {
    volatile u32 *port = (volatile u32 *)MSDC_REG(dev, MSDC_RXDATA);
    u32 words          = len / 4;

    while (words--)
        (void)*port;
}

static int msdc_cmd_ready(struct mmc_dev *dev, u32 opcode, u32 resp_type, u32 dtype) {
    bool needs_data_path = resp_type == MMC_RSP_R1B || dtype != SDC_DTYP_NONE;
    u32 sts;

    if (msdc_fifo_rx_bytes(dev) || msdc_fifo_tx_bytes(dev))
        msdc_reset(dev);

    if (timer_poll(MSDC_REG(dev, SDC_STS), sts, !(sts & SDC_STS_CMDBUSY), MSDC_BUSY_TIMEOUT_US)) {
        printf("[MMC] cmd%u command line busy (sts=0x%08x)\n", opcode, sts);
        return MMC_ERR_BUSY;
    }

    if (!needs_data_path)
        return MMC_ERR_NONE;

    if (timer_poll(MSDC_REG(dev, SDC_STS), sts, !(sts & SDC_STS_SDCBUSY), MSDC_BUSY_TIMEOUT_US)) {
        printf("[MMC] cmd%u data path busy (sts=0x%08x)\n", opcode, sts);
        return MMC_ERR_BUSY;
    }

    return MMC_ERR_NONE;
}

static void msdc_send_cmd(struct mmc_dev *dev, u32 cmd, u32 arg) {
    msdc_write32(dev, SDC_ARG, arg);

    wmb();
    msdc_write32(dev, SDC_CMD, cmd);
}

static void msdc_read_resp(struct mmc_dev *dev, u32 resp_type, u32 *resp) {
    if (!resp)
        return;

    if (resp_type != MMC_RSP_R2) {
        resp[0] = msdc_read32(dev, SDC_RESP0);
        return;
    }

    /* NOTE: This is BE!! */
    resp[0] = msdc_read32(dev, SDC_RESP3);
    resp[1] = msdc_read32(dev, SDC_RESP2);
    resp[2] = msdc_read32(dev, SDC_RESP1);
    resp[3] = msdc_read32(dev, SDC_RESP0);
}

int msdc_cmd(struct mmc_dev *dev, u32 opcode, u32 arg, u32 resp_type, u32 dtype, bool write,
             u32 *resp) {
    u32 cmd = FIELD_PREP(SDC_CMD_OPC, opcode) | FIELD_PREP(SDC_CMD_RSPTYP, resp_type);
    u32 ints;
    u32 sts;
    int err;

    err = msdc_cmd_ready(dev, opcode, resp_type, dtype);

    if (err) {
        msdc_reset(dev);
        return err;
    }

    if (dtype != SDC_DTYP_NONE) {
        cmd |= FIELD_PREP(SDC_CMD_DTYP, dtype) | FIELD_PREP(SDC_CMD_BLKLEN, dev->blklen);
        cmd |= write ? SDC_CMD_RW : 0;
    }

    msdc_write32(dev, MSDC_INT, msdc_read32(dev, MSDC_INT));
    msdc_send_cmd(dev, cmd, arg);

    if (timer_poll(MSDC_REG(dev, MSDC_INT), ints, ints & MSDC_INT_CMD_MASK, MSDC_CMD_TIMEOUT_US)) {
        sts = msdc_read32(dev, SDC_STS);
        printf("[MMC] cmd%u no response (sts=0x%08x)\n", opcode, sts);
        msdc_reset(dev);
        return MMC_ERR_TIMEOUT;
    }

    msdc_write32(dev, MSDC_INT, ints & MSDC_INT_CMD_MASK);

    if (ints & (MSDC_INT_CMDTMO | MSDC_INT_RSPCRCERR)) {
        err = ints & MSDC_INT_CMDTMO ? MMC_ERR_TIMEOUT : MMC_ERR_BADCRC;

        printf("[MMC] cmd%u %s (ints=0x%08x)\n", opcode, mmc_error_name(err), ints);
        msdc_reset(dev);
        return err;
    }

    msdc_read_resp(dev, resp_type, resp);

    return MMC_ERR_NONE;
}

u32 msdc_timeout_us(u32 sz) {
    return 1000000u + (sz >> 10) * 1000u;
}

int msdc_wait_xfer(struct mmc_dev *dev, u32 sz) {
    u32 ints;
    int err;

    if (timer_poll(MSDC_REG(dev, MSDC_INT), ints, ints & MSDC_INT_DATA_MASK, msdc_timeout_us(sz))) {
        printf("[MMC] transfer timeout (ints=0x%08x)\n", ints);
        msdc_reset(dev);
        return MMC_ERR_TIMEOUT;
    }

    msdc_write32(dev, MSDC_INT, ints & MSDC_INT_DATA_MASK);

    if (ints & (MSDC_INT_DATTMO | MSDC_INT_DATCRCERR)) {
        err = ints & MSDC_INT_DATTMO ? MMC_ERR_TIMEOUT : MMC_ERR_BADCRC;

        printf("[MMC] transfer %s (ints=0x%08x)\n", mmc_error_name(err), ints);
        msdc_reset(dev);
        return err;
    }

    return MMC_ERR_NONE;
}

int msdc_pio_read(struct mmc_dev *dev, u8 *buf, u32 sz) {
    u32 start = timer_get_tick();
    u32 limit = timer_time2tick_us(msdc_timeout_us(sz));
    u32 left  = sz;

    if (sz & 3) {
        printf("[MMC] read size not aligned sz=%u\n", sz);
        return MMC_ERR_INVALID;
    }

    while (left) {
        u32 ints = msdc_read32(dev, MSDC_INT);
        u32 chunk;

        if (ints & (MSDC_INT_DATTMO | MSDC_INT_DATCRCERR)) {
            int err = ints & MSDC_INT_DATTMO ? MMC_ERR_TIMEOUT : MMC_ERR_BADCRC;

            printf("[MMC] read %s (ints=0x%08x) left=%u\n", mmc_error_name(err), ints, left);
            msdc_write32(dev, MSDC_INT, ints & MSDC_INT_DATA_MASK);
            msdc_reset(dev);

            return err;
        }

        chunk = msdc_fifo_rx_bytes(dev);

        if (chunk > left)
            chunk = left;

        chunk &= ~3u;

        if (!chunk) {
            if (timer_timeout_tick(start, limit)) {
                printf("[MMC] read stalled left=%u\n", left);
                msdc_reset(dev);

                return MMC_ERR_TIMEOUT;
            }

            continue;
        }

        msdc_fifo_read(dev, buf, chunk);
        buf += chunk;
        left -= chunk;
    }

    return msdc_wait_xfer(dev, sz);
}

int msdc_pio_write(struct mmc_dev *dev, const u8 *buf, u32 sz) {
    u32 start = timer_get_tick();
    u32 limit = timer_time2tick_us(msdc_timeout_us(sz));
    u32 left  = sz;

    if (sz & 3) {
        printf("[MMC] write size not word aligned sz=%u\n", sz);
        return MMC_ERR_INVALID;
    }

    while (left) {
        u32 ints = msdc_read32(dev, MSDC_INT);
        u32 chunk;

        if (ints & (MSDC_INT_DATTMO | MSDC_INT_DATCRCERR)) {
            int err = ints & MSDC_INT_DATTMO ? MMC_ERR_TIMEOUT : MMC_ERR_BADCRC;

            printf("[MMC] write %s (ints=0x%08x) left=%u\n", mmc_error_name(err), ints, left);
            msdc_write32(dev, MSDC_INT, ints & MSDC_INT_DATA_MASK);
            msdc_reset(dev);

            return err;
        }

        chunk = MMC_FIFO_SZ - msdc_fifo_tx_bytes(dev);

        if (chunk > left)
            chunk = left;

        chunk &= ~3u;

        if (!chunk) {
            if (timer_timeout_tick(start, limit)) {
                printf("[MMC] write stalled left=%u\n", left);
                msdc_reset(dev);

                return MMC_ERR_TIMEOUT;
            }

            continue;
        }

        msdc_fifo_write(dev, buf, chunk);
        buf += chunk;
        left -= chunk;
    }

    return msdc_wait_xfer(dev, sz);
}

bool msdc_dma_usable(struct mmc_dev *dev, const void *buf, u32 sz) {
    UNUSED(dev);

    if (!sz || sz > MSDC_DMA_MAX_LEN)
        return false;

    return (((uptr)buf | sz) & (MMC_DMA_ALIGN - 1)) == 0;
}

int msdc_dma_setup(struct mmc_dev *dev, const void *buf, u32 sz, enum mmc_dir dir) {
    u32 ctrl = FIELD_PREP(MSDC_DMA_CTRL_BRUSTSZ, MSDC_BURST_64B) | MSDC_DMA_CTRL_LASTBUF;

    if (!msdc_dma_usable(dev, buf, sz))
        return MMC_ERR_INVALID;

    if (dir == MMC_WRITE)
        flush_dcache_range((uptr)buf, sz);
    else
        clean_invalidate_dcache_range((uptr)buf, sz);

    ctrl |= FIELD_PREP(MSDC_DMA_CTRL_XFERSZ, sz);

    msdc_use_dma(dev);
    msdc_write32(dev, MSDC_DMA_SA, (u32)(uptr)buf);
    msdc_write32(dev, MSDC_DMA_LEN, sz);
    msdc_write32(dev, MSDC_DMA_CTRL, ctrl);

    wmb();

    return MMC_ERR_NONE;
}

void msdc_dma_cancel(struct mmc_dev *dev) {
    u32 cfg;

    msdc_setbits32(dev, MSDC_DMA_CTRL, MSDC_DMA_CTRL_STOP);

    if (timer_poll(MSDC_REG(dev, MSDC_DMA_CFG), cfg, !(cfg & MSDC_DMA_CFG_STS),
                   MSDC_RESET_TIMEOUT_US))
        printf("[MMC] dma stop timeout (cfg=0x%08x)\n", cfg);

    msdc_write32(dev, MSDC_DMA_CTRL, dev->saved_dma_ctrl);
    msdc_restore_mode(dev);
}

int msdc_dma_finish(struct mmc_dev *dev, void *buf, u32 sz, enum mmc_dir dir) {
    u32 start = timer_get_tick();
    u32 limit = timer_time2tick_us(msdc_timeout_us(sz));
    int err   = MMC_ERR_NONE;

    msdc_setbits32(dev, MSDC_DMA_CTRL, MSDC_DMA_CTRL_START);

    for (;;) {
        u32 ints = msdc_read32(dev, MSDC_INT);
        u32 cfg;

        if (ints & MSDC_INT_DMA_ERR_MASK) {
            err = ints & MSDC_INT_DATTMO ? MMC_ERR_TIMEOUT : MMC_ERR_BADCRC;

            printf("[MMC] dma %s (ints=0x%08x)\n", mmc_error_name(err), ints);
            msdc_write32(dev, MSDC_INT, ints & MSDC_INT_DMA_ERR_MASK);
            break;
        }

        cfg = msdc_read32(dev, MSDC_DMA_CFG);

        if (!(cfg & MSDC_DMA_CFG_STS) && (ints & MSDC_INT_XFER_COMPL))
            break;

        if (timer_timeout_tick(start, limit)) {
            printf("[MMC] dma timeout (ints=0x%08x cfg=0x%08x)\n", ints, cfg);
            err = MMC_ERR_TIMEOUT;
            break;
        }
    }

    msdc_write32(dev, MSDC_INT, MSDC_INT_XFER_COMPL);
    msdc_dma_cancel(dev);

    if (dir == MMC_READ)
        invalidate_dcache_range((uptr)buf, sz);

    if (err)
        msdc_reset(dev);

    return err;
}
