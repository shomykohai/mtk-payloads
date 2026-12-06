/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#ifndef MMC_H
#define MMC_H

#include <types.h>
#include <mmio.h>
#include <lib/debug.h>
#include <drivers/mmc/msdc_regs.h>

#ifndef CONFIG_MMC_DEBUG
#define CONFIG_MMC_DEBUG 0
#endif

#define mmc_dbg(...) debug_if(CONFIG_MMC_DEBUG, __VA_ARGS__)

#define MMC_GO_IDLE_STATE        0
#define MMC_SEND_OP_COND         1
#define MMC_ALL_SEND_CID         2
#define MMC_SET_RELATIVE_ADDR    3
#define MMC_SWITCH               6
#define MMC_SELECT_CARD          7
#define MMC_SEND_EXT_CSD         8
#define MMC_SEND_CSD             9
#define MMC_SEND_CID             10
#define MMC_SEND_STATUS          13
#define MMC_SET_BLOCKLEN         16
#define MMC_READ_SINGLE_BLOCK    17
#define MMC_READ_MULTIPLE_BLOCK  18
#define MMC_SET_BLOCK_COUNT      23
#define MMC_WRITE_BLOCK          24
#define MMC_WRITE_MULTIPLE_BLOCK 25

#define MMC_ERR_NONE    0
#define MMC_ERR_TIMEOUT (-1)
#define MMC_ERR_BADCRC  (-2)
#define MMC_ERR_BUSY    (-3)
#define MMC_ERR_INVALID (-4)

#define MMC_RSP_NONE 0
#define MMC_RSP_R1   1
#define MMC_RSP_R2   2
#define MMC_RSP_R3   3
#define MMC_RSP_R1B  7

#define MMC_CARD_BUSY         (1u << 31) /* OCR, 1 = power up finished */
#define MMC_OCR_ACCESS_SECTOR (1 << 30)
#define MMC_OCR_VOLTAGE_MASK  0x00FF8000

#define R1_SWITCH_ERROR        (1 << 7)
#define R1_READY_FOR_DATA      (1 << 8)
#define R1_CURRENT_STATE_MASK  0x00001E00
#define R1_CURRENT_STATE_SHIFT 9

#define R1_STATE_IDLE  0
#define R1_STATE_READY 1
#define R1_STATE_IDENT 2
#define R1_STATE_STBY  3
#define R1_STATE_TRAN  4
#define R1_STATE_DATA  5
#define R1_STATE_RCV   6
#define R1_STATE_PRG   7

#define R1_STATE(status) (((status) & R1_CURRENT_STATE_MASK) >> R1_CURRENT_STATE_SHIFT)

#define EXT_CSD_SEC_FEATURE       231
#define EXT_CSD_BOOT_SIZE_MULT    226
#define EXT_CSD_HC_ERASE_GRP_SIZE 224
#define EXT_CSD_REL_WR_SEC_C      222
#define EXT_CSD_HC_WP_GRP_SIZE    221
#define EXT_CSD_DEVICE_LIFE_B     269
#define EXT_CSD_DEVICE_LIFE_A     268
#define EXT_CSD_PRE_EOL_INFO      267
#define EXT_CSD_SEC_CNT           212
#define EXT_CSD_DEVICE_TYPE       196
#define EXT_CSD_REV               192
#define EXT_CSD_HS_TIMING         185
#define EXT_CSD_BUS_WIDTH         183
#define EXT_CSD_PART_CONFIG       179
#define EXT_CSD_ERASE_GROUP_DEF   175
#define EXT_CSD_RPMB_SIZE_MULT    168
#define EXT_CSD_RST_N_FUNCTION    162
#define EXT_CSD_PART_SUPPORT      160

#define EXT_CSD_HS_26      (1 << 0)
#define EXT_CSD_HS_52      (1 << 1)
#define EXT_CSD_DDR_52_1V8 (1 << 2) /* 1.8V or 3V */
#define EXT_CSD_DDR_52_1V2 (1 << 3)
#define EXT_CSD_HS200_1V8  (1 << 4)
#define EXT_CSD_HS200_1V2  (1 << 5)
#define EXT_CSD_HS400_1V8  (1 << 6)
#define EXT_CSD_HS400_1V2  (1 << 7)

#define EXT_CSD_BUS_WIDTH_1 0
#define EXT_CSD_BUS_WIDTH_4 1
#define EXT_CSD_BUS_WIDTH_8 2

#define EXT_CSD_TIMING_LEGACY 0
#define EXT_CSD_TIMING_HS     1

#define EXT_CSD_PART_ACCESS (0x7 << 0)
#define EXT_CSD_BOOT_PART   (0x7 << 3)
#define EXT_CSD_BOOT_ACK    (1 << 6)

#define MMC_PART_USER  0
#define MMC_PART_BOOT0 1
#define MMC_PART_BOOT1 2
#define MMC_PART_RPMB  3

#define MMC_SWITCH_MODE_WRITE_BYTE 3
#define MMC_SWITCH_ARG(index, value) \
    ((u32)(MMC_SWITCH_MODE_WRITE_BYTE) << 24 | (u32)(index) << 16 | (u32)(value) << 8)

#define CMD23_RELIABLE_WRITE (1u << 31)

#define MMC_FIFO_SZ  128
#define MMC_BLOCK_SZ 512

#define MMC_DMA_ALIGN 64

struct mmc_host {
    void *card;
    u64 max_hw_segs;
    u64 max_phys_segs;
    u64 max_seg_size;
    u32 max_blk_size;
    u32 max_blk_count;
    u32 base;
};

struct mmc_card {
    struct mmc_host *host;
    u32 nblks;
    u32 blklen;
    u32 ocr;
    u32 maxhz;
    u32 uhs_mode;
    u32 rca;
    u32 type;
    u16 state;
    u16 ready;
    u32 raw_cid[4];
    u32 raw_csd[4];
    u32 raw_scr[2];
    u8 raw_ext_csd[512];
};

enum mmc_xfer {
    MMC_XFER_PIO = 0,
    MMC_XFER_DMA_BASIC,
    MMC_XFER_DMA_DESC,
};

enum mmc_dir {
    MMC_READ = 0,
    MMC_WRITE,
};

struct mmc_dev {
    uptr base;
    u32 rca;
    u8 *ext_csd;
    u8 ext_csd_local[512] __attribute__((aligned(MMC_DMA_ALIGN)));
    bool attached;
    /* PIO configuration before attaching */
    bool saved_pio;
    u8 xfer_mode;
    u8 bus_width;
    u32 blklen;
    /* The value of DMA_CTRL reg before attaching */
    u32 saved_dma_ctrl;
    u32 sectors;
};

/* mmc init flags */
#define MMC_INIT_ATTACH     0
#define MMC_INIT_FULL       (1 << 0)
#define MMC_INIT_NO_EXT_CSD (1 << 1)

int mmc_init(struct mmc_dev *dev, uptr base, u32 flags);
int mmc_attach_card(struct mmc_dev *dev, void *da_card);

void mmc_dev_copy(struct mmc_dev *dst, const struct mmc_dev *src);

void msdc_init(struct mmc_dev *dev);
void msdc_reset(struct mmc_dev *dev);
void msdc_probe_state(struct mmc_dev *dev);

int msdc_set_clk(struct mmc_dev *dev, u32 clk_bits);
void msdc_set_bus_width(struct mmc_dev *dev, u8 width);

u32 msdc_timeout_us(u32 sz);
int msdc_cmd(struct mmc_dev *dev, u32 opcode, u32 arg, u32 resp_type, u32 dtype, bool write,
             u32 *resp);

void msdc_use_fifo(struct mmc_dev *dev);
void msdc_use_dma(struct mmc_dev *dev);
void msdc_restore_mode(struct mmc_dev *dev);
void msdc_set_xfer_mode(struct mmc_dev *dev, u8 mode);

u32 msdc_fifo_rx_bytes(struct mmc_dev *dev);
u32 msdc_fifo_tx_bytes(struct mmc_dev *dev);

void msdc_fifo_read(struct mmc_dev *dev, u8 *buf, u32 len);
void msdc_fifo_write(struct mmc_dev *dev, const u8 *buf, u32 len);
void msdc_fifo_skip(struct mmc_dev *dev, u32 len);

int msdc_pio_read(struct mmc_dev *dev, u8 *buf, u32 sz);
int msdc_pio_write(struct mmc_dev *dev, const u8 *buf, u32 sz);
int msdc_wait_xfer(struct mmc_dev *dev, u32 sz);

bool msdc_dma_usable(struct mmc_dev *dev, const void *buf, u32 sz);
int msdc_dma_setup(struct mmc_dev *dev, const void *buf, u32 sz, enum mmc_dir dir);
int msdc_dma_finish(struct mmc_dev *dev, void *buf, u32 sz, enum mmc_dir dir);
void msdc_dma_cancel(struct mmc_dev *dev);

int mmc_go_idle(struct mmc_dev *dev);
int mmc_send_op_cond(struct mmc_dev *dev, u32 ocr, u32 *rocr);
int mmc_all_send_cid(struct mmc_dev *dev, u32 *cid);
int mmc_set_relative_addr(struct mmc_dev *dev, u32 rca);
int mmc_switch(struct mmc_dev *dev, u8 index, u8 value);
int mmc_select_card(struct mmc_dev *dev, u32 rca);
int mmc_send_ext_csd(struct mmc_dev *dev);
int mmc_send_status(struct mmc_dev *dev, u32 *status);
int mmc_set_blocklen(struct mmc_dev *dev, u32 len);
int mmc_set_block_count(struct mmc_dev *dev, u32 blocks, bool reliable);

int mmc_send_csd(struct mmc_dev *dev, u32 *csd);
int mmc_send_cid(struct mmc_dev *dev, u32 *cid);

int mmc_wait_ready(struct mmc_dev *dev);
int mmc_switch_part(struct mmc_dev *dev, u8 part);
u8 mmc_get_part(struct mmc_dev *dev);

int mmc_read_block(struct mmc_dev *dev, u32 blk, void *buf);
int mmc_write_block(struct mmc_dev *dev, u32 blk, const void *buf);
int mmc_read_blocks(struct mmc_dev *dev, u32 blk, void *buf, u32 count);
int mmc_write_blocks(struct mmc_dev *dev, u32 blk, const void *buf, u32 count);

int mmc_rpmb_write_frames(struct mmc_dev *dev, const u8 *frames, u32 count, bool reliable);
int mmc_rpmb_read_frames(struct mmc_dev *dev, u8 *frames, u32 count);

#if CONFIG_MMC_DEBUG
void mmc_dump_card(struct mmc_dev *dev);
void msdc_dump_regs(struct mmc_dev *dev);
#endif

#endif /* MMC_H */
