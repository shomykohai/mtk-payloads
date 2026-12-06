/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#ifndef MSDC_REG_H
#define MSDC_REG_H

struct mmc_dev;

#define MSDC_REG(dev, off) ((uptr)(dev)->base + (off))

/* MMIO helpers */
u32 msdc_read32(struct mmc_dev *dev, u32 off);
void msdc_write32(struct mmc_dev *dev, u32 off, u32 val);
void msdc_setbits32(struct mmc_dev *dev, u32 off, u32 set);
void msdc_clrbits32(struct mmc_dev *dev, u32 off, u32 clr);
void msdc_clrsetbits32(struct mmc_dev *dev, u32 off, u32 clr, u32 set);
void msdc_set_field(struct mmc_dev *dev, u32 off, u32 mask, u32 val);
u32 msdc_get_field(struct mmc_dev *dev, u32 off, u32 mask);

#define MSDC_CFG        0x00
#define MSDC_IOCON      0x04
#define MSDC_PS         0x08
#define MSDC_INT        0x0C
#define MSDC_INTEN      0x10
#define MSDC_FIFOCS     0x14
#define MSDC_TXDATA     0x18
#define MSDC_RXDATA     0x1C
#define SDC_CFG         0x30
#define SDC_CMD         0x34
#define SDC_ARG         0x38
#define SDC_STS         0x3C
#define SDC_RESP0       0x40
#define SDC_RESP1       0x44
#define SDC_RESP2       0x48
#define SDC_RESP3       0x4C
#define SDC_BLK_NUM     0x50
#define SDC_CSTS        0x58
#define SDC_CSTS_EN     0x5C
#define SDC_DCRC_STS    0x60
#define EMMC_CFG0       0x70
#define EMMC_CFG1       0x74
#define EMMC_STS        0x78
#define EMMC_IOCON      0x7C
#define SDC_ACMD_RESP   0x80
#define MSDC_DMA_SA     0x90
#define MSDC_DMA_CA     0x94
#define MSDC_DMA_CTRL   0x98
#define MSDC_DMA_CFG    0x9C
#define MSDC_DMA_LEN    0xA8
#define MSDC_PATCH_BIT0 0xB0
#define MSDC_PATCH_BIT1 0xB4

#define MSDC_CFG_MODE    (1 << 0) /* 1 = SD/MMC */
#define MSDC_CFG_CKPDN   (1 << 1) /* 1 = card clock keeps running */
#define MSDC_CFG_RST     (1 << 2) /* self clearing */
#define MSDC_CFG_PIO     (1 << 3) /* 1 = FIFO, 0 = DMA */
#define MSDC_CFG_CKDRVEN (1 << 4)
#define MSDC_CFG_BV18SDT (1 << 5)
#define MSDC_CFG_BV18PSS (1 << 6)
#define MSDC_CFG_CKSTB   (1 << 7)
#define MSDC_CFG_CKDIV   (0xFF << 8)

#define MSDC_CFG_CLK_MASK 0x003FFF00

#define MSDC_IOCON_RSPL (1 << 1)
#define MSDC_IOCON_DSPL (1 << 2)

#define MSDC_PS_CDEN       (1 << 0)
#define MSDC_PS_CDSTS      (1 << 1)
#define MSDC_PS_CDDEBOUNCE (0xF << 12)
#define MSDC_PS_DAT        (0xFF << 16)
#define MSDC_PS_CMD        (1 << 24)
#define MSDC_PS_WP         (1u << 31)

#define MSDC_INT_MMCIRQ      (1 << 0)
#define MSDC_INT_CDSC        (1 << 1)
#define MSDC_INT_ACMDRDY     (1 << 3)
#define MSDC_INT_ACMDTMO     (1 << 4)
#define MSDC_INT_ACMDCRCERR  (1 << 5)
#define MSDC_INT_DMAQ_EMPTY  (1 << 6)
#define MSDC_INT_SDIOIRQ     (1 << 7)
#define MSDC_INT_CMDRDY      (1 << 8)
#define MSDC_INT_CMDTMO      (1 << 9)
#define MSDC_INT_RSPCRCERR   (1 << 10)
#define MSDC_INT_CSTA        (1 << 11)
#define MSDC_INT_XFER_COMPL  (1 << 12)
#define MSDC_INT_DXFER_DONE  (1 << 13)
#define MSDC_INT_DATTMO      (1 << 14)
#define MSDC_INT_DATCRCERR   (1 << 15)
#define MSDC_INT_ACMD19_DONE (1 << 16)
#define MSDC_INT_BDCSERR     (1 << 17)
#define MSDC_INT_GPDCSERR    (1 << 18)

#define MSDC_INT_CMD_MASK  (MSDC_INT_CMDRDY | MSDC_INT_CMDTMO | MSDC_INT_RSPCRCERR)
#define MSDC_INT_DATA_MASK (MSDC_INT_XFER_COMPL | MSDC_INT_DATTMO | MSDC_INT_DATCRCERR)

#define MSDC_INT_DMA_ERR_MASK \
    (MSDC_INT_DATTMO | MSDC_INT_DATCRCERR | MSDC_INT_BDCSERR | MSDC_INT_GPDCSERR)

#define MSDC_FIFOCS_RXCNT (0xFF << 0)
#define MSDC_FIFOCS_TXCNT (0xFF << 16)
#define MSDC_FIFOCS_CLR   (1u << 31)

#define SDC_CFG_SDIOINTWKUP (1 << 0)
#define SDC_CFG_INSWKUP     (1 << 1)
#define SDC_CFG_BUSWIDTH    (0x3 << 16)
#define SDC_CFG_SDIO        (1 << 19)
#define SDC_CFG_SDIOIDE     (1 << 20)
#define SDC_CFG_INTATGAP    (1 << 21)
#define SDC_CFG_DTOC        (0xFFu << 24)

/* Data Timeout Counter */
#define SDC_CFG_DTOC_MAX 0xFF

#define SDC_BUSWIDTH_1 0
#define SDC_BUSWIDTH_4 1
#define SDC_BUSWIDTH_8 2

#define SDC_CMD_OPC     (0x3F << 0)
#define SDC_CMD_BRK     (1 << 6)
#define SDC_CMD_RSPTYP  (0x7 << 7)
#define SDC_CMD_DTYP    (0x3 << 11)
#define SDC_CMD_RW      (1 << 13)
#define SDC_CMD_STOP    (1 << 14)
#define SDC_CMD_GOIRQ   (1 << 15)
#define SDC_CMD_BLKLEN  (0xFFF << 16)
#define SDC_CMD_AUTOCMD (0x3 << 28)
#define SDC_CMD_VOLSWTH (1 << 30)

#define SDC_DTYP_NONE   0
#define SDC_DTYP_SINGLE 1
#define SDC_DTYP_MULTI  2
#define SDC_DTYP_STREAM 3

#define SDC_STS_SDCBUSY   (1 << 0)
#define SDC_STS_CMDBUSY   (1 << 1)
#define SDC_STS_SWR_COMPL (1u << 31)

#define EMMC_CFG0_BOOTSTART  (1 << 0)
#define EMMC_CFG0_BOOTSTOP   (1 << 1)
#define EMMC_CFG0_BOOTMODE   (1 << 2)
#define EMMC_CFG0_BOOTACKDIS (1 << 3)
#define EMMC_CFG0_BOOTSUPP   (1 << 15)

#define EMMC_IOCON_BOOTRST (1 << 0)

#define MSDC_DMA_CTRL_START   (1 << 0)
#define MSDC_DMA_CTRL_STOP    (1 << 1)
#define MSDC_DMA_CTRL_RESUME  (1 << 2)
#define MSDC_DMA_CTRL_MODE    (1 << 8)
#define MSDC_DMA_CTRL_LASTBUF (1 << 10)
#define MSDC_DMA_CTRL_BRUSTSZ (0x7 << 12)

#define MSDC_DMA_CTRL_XFERSZ (0xFFFFu << 16)
#define MSDC_DMA_MAX_LEN     0xFFFF

#define MSDC_DMA_CFG_STS    (1 << 0)
#define MSDC_DMA_CFG_DECSEN (1 << 1)

#define MSDC_BURST_16B 3
#define MSDC_BURST_32B 4
#define MSDC_BURST_64B 5

#endif /* MSDC_REG_H */
