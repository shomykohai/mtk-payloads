/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <types.h>
#include <drivers/mmc.h>
#include <mmio.h>
#include <lib/libc.h>
#include <lib/debug.h>

#define mmc_section(fmt, ...) printf("[MMC] " fmt "\n", ##__VA_ARGS__)
#define mmc_section_end()     printf("[MMC]\n")

#define MMC_FIELD "[MMC]   %-15s "

#define MMC_REGS_PER_LINE 3

#define CID_MID     0 /* manufacturer */
#define CID_CBX     1
#define CID_OID     2 /* oem */
#define CID_PNM     3 /* product name */
#define CID_PNM_LEN 6
#define CID_PRV     9  /* product revision */
#define CID_MDT     14 /* manufacturing date */

#define PRE_EOL_NORMAL  0x01
#define PRE_EOL_WARNING 0x02
#define PRE_EOL_URGENT  0x03

#define EXT_CSD_REV_5_0 7

#define SEC_FEATURE_ERASE    (1u << 0)
#define SEC_FEATURE_BBM      (1u << 2)
#define SEC_FEATURE_GC       (1u << 4)
#define SEC_FEATURE_SANITIZE (1u << 6)

#define MSDC_REG_ENTRY(r) { r, #r }

struct mmc_bit_name {
    u8 bit;
    const char *name;
};

struct msdc_reg {
    u32 off;
    const char *name;
};

static const struct msdc_reg msdc_reg_list[] = {
    MSDC_REG_ENTRY(MSDC_CFG),    MSDC_REG_ENTRY(MSDC_PS), MSDC_REG_ENTRY(MSDC_INTEN),
    MSDC_REG_ENTRY(MSDC_INT),    MSDC_REG_ENTRY(SDC_CFG), MSDC_REG_ENTRY(SDC_STS),
    MSDC_REG_ENTRY(MSDC_FIFOCS),
};

static const char *mmc_vendor_name(u32 mid) {
    switch (mid) {
        case 0x13:
            return "Micron";
        case 0x15:
            return "Samsung";
        case 0x45:
            return "SanDisk";
        case 0x90:
            return "Hynix";
        default:
            return "unknown";
    }
}

static const char *mmc_package_name(u32 cbx) {
    switch (cbx) {
        case 0:
            return "removable";
        case 1:
            return "BGA";
        default:
            return "reserved";
    }
}

static const char *mmc_spec_vers_name(u32 vers) {
    switch (vers) {
        case 0:
            return "1.0 to 1.2";
        case 1:
            return "1.4";
        case 2:
            return "2.0 to 2.2";
        case 3:
            return "3.1 to 3.31";
        case 4:
            return "4.0 or later";
        default:
            return "unknown";
    }
}

static const char *mmc_ext_csd_version(u8 rev) {
    switch (rev) {
        case 0:
            return "eMMC 4.0";
        case 1:
            return "eMMC 4.1";
        case 2:
            return "eMMC 4.2";
        case 3:
            return "eMMC 4.3";
        case 5:
            return "eMMC 4.41";
        case 6:
            return "eMMC 4.5";
        case 7:
            return "eMMC 5.0";
        case 8:
            return "eMMC 5.1";
        default:
            return "unknown";
    }
}

static const char *mmc_timing_name(u8 timing) {
    switch (timing & 0xF) {
        case EXT_CSD_TIMING_LEGACY:
            return "legacy";
        case EXT_CSD_TIMING_HS:
            return "high speed";
        case 2:
            return "HS200";
        case 3:
            return "HS400";
        default:
            return "unknown";
    }
}

static const char *mmc_xfer_name(u8 mode) {
    switch (mode) {
        case MMC_XFER_PIO:
            return "FIFO";
        case MMC_XFER_DMA_BASIC:
            return "DMA";
        default:
            return "DMA-desc";
    }
}

static const char *mmc_part_name(u32 part) {
    switch (part) {
        case MMC_PART_USER:
            return "user area";
        case MMC_PART_BOOT0:
            return "boot 1";
        case MMC_PART_BOOT1:
            return "boot 2";
        case MMC_PART_RPMB:
            return "RPMB";
        default:
            return "general purpose";
    }
}

static const char *mmc_boot_part_name(u32 part) {
    switch (part) {
        case 0:
            return "nowhere";
        case 1:
            return "boot 1";
        case 2:
            return "boot 2";
        case 7:
            // Advancement Made!
            // How Did We Get Here?
            return "user area";
        default:
            return "unknown";
    }
}

static const char *mmc_rst_n_name(u8 value) {
    switch (value) {
        case 0:
            return "temporarily disabled";
        case 1:
            return "permanently enabled";
        case 2:
            return "permanently disabled";
        default:
            return "unknown";
    }
}

static const char *mmc_eol_name(u8 pre_eol) {
    switch (pre_eol) {
        case PRE_EOL_NORMAL:
            return "normal";
        case PRE_EOL_WARNING:
            return "warning, 80% of the reserved blocks are used";
        case PRE_EOL_URGENT:
            return "urgent, 90% of the reserved blocks are used";
        default:
            return "not reported";
    }
}

static void mmc_cid_name(const u8 *pnm, char *name) {
    u32 kept = CID_PNM_LEN;

    memcpy(name, pnm, CID_PNM_LEN);
    name[CID_PNM_LEN] = '\0';

    for (u32 i = 0; i < CID_PNM_LEN; i++) {
        if (name[i] < 0x20 || name[i] > 0x7E)
            name[i] = '.';
    }

    while (kept > 0 && (pnm[kept - 1] == 0 || pnm[kept - 1] == ' '))
        kept--;

    name[kept] = '\0';
}

static u32 mmc_cid_year(u8 mdt, u32 ext_csd_rev) {
    u32 year = (mdt & 0xF) + 1997;

    if (ext_csd_rev >= 5 && year < 2010)
        year += 16;

    return year;
}

static void mmc_dump_cid(struct mmc_dev *dev, u32 ext_csd_rev) {
    char name[CID_PNM_LEN + 1];
    u32 cid[4];
    u8 cid_bytes[sizeof(cid)];
    u32 manufacturer;
    u32 package;
    u32 oem;
    u32 revision;
    u32 serial;
    u32 date;
    u32 month;
    u32 year;
    u32 major;
    u32 minor;

    if (mmc_send_cid(dev, cid)) {
        mmc_section("Failed to read the CID");
        mmc_section_end();
        return;
    }

    serial = cid[2] << 16 | cid[3] >> 16;

    for (u32 i = 0; i < ARRAY_SIZE(cid); i++) {
        cid_bytes[i * 4 + 0] = cid[i] >> 24;
        cid_bytes[i * 4 + 1] = cid[i] >> 16;
        cid_bytes[i * 4 + 2] = cid[i] >> 8;
        cid_bytes[i * 4 + 3] = cid[i];
    }

    manufacturer = cid_bytes[CID_MID];
    package      = cid_bytes[CID_CBX] & 0x3;
    oem          = cid_bytes[CID_OID];
    revision     = cid_bytes[CID_PRV];
    date         = cid_bytes[CID_MDT];
    month        = date >> 4;
    year         = mmc_cid_year(date, ext_csd_rev);
    major        = revision >> 4;
    minor        = revision & 0xF;

    mmc_cid_name(&cid_bytes[CID_PNM], name);

    mmc_section("CID");
    printf(MMC_FIELD "%08x%08x%08x%08x\n", "raw", cid[0], cid[1], cid[2], cid[3]);
    printf(MMC_FIELD "%s rev %u.%u\n", "product", name, major, minor);
    printf(MMC_FIELD "%s (0x%02x)\n", "manufacturer", mmc_vendor_name(manufacturer), manufacturer);
    printf(MMC_FIELD "0x%02x\n", "OEM", oem);
    printf(MMC_FIELD "%s\n", "type", mmc_package_name(package));
    printf(MMC_FIELD "0x%08x\n", "serial", serial);
    printf(MMC_FIELD "%u/%u\n", "manufactured", month, year);
    mmc_section_end();
}

static void mmc_dump_csd(struct mmc_dev *dev) {
    u32 csd[4];
    u32 structure;
    u32 spec_vers;
    u32 taac;
    u32 nsac;
    u32 tran_speed;
    u32 ccc;
    u32 max_blk_len;
    u32 read_block;
    const char *where;

    if (mmc_send_csd(dev, csd)) {
        mmc_section("Failed to read the CSD");
        mmc_section_end();
        return;
    }

    // If set, version is in EXT_CSD
    structure   = csd[0] >> 30;
    spec_vers   = (csd[0] >> 26) & 0xF;
    taac        = (csd[0] >> 16) & 0xFF;
    nsac        = (csd[0] >> 8) & 0xFF;
    tran_speed  = csd[0] & 0xFF;
    ccc         = csd[1] >> 20;
    max_blk_len = csd[1] >> 16 & 0xF;
    read_block  = 1 << max_blk_len; // 512 bytes

    where = structure == 3 ? " (see EXT_CSD)" : "";

    mmc_section("CSD");
    printf(MMC_FIELD "%08x%08x%08x%08x\n", "raw", csd[0], csd[1], csd[2], csd[3]);
    printf(MMC_FIELD "%u%s\n", "structure", structure, where);
    printf(MMC_FIELD "%u (%s)\n", "spec version", spec_vers, mmc_spec_vers_name(spec_vers));
    printf(MMC_FIELD "0x%02x\n", "TAAC", taac);
    printf(MMC_FIELD "%u\n", "NSAC", nsac);
    printf(MMC_FIELD "0x%02x\n", "max bus freq", tran_speed);
    printf(MMC_FIELD "0x%03x\n", "cmd classes", ccc);
    printf(MMC_FIELD "%u bytes\n", "read block len", read_block);
    mmc_section_end();
}

static const struct mmc_bit_name mmc_speed_names[] = {
    { EXT_CSD_HS_26, "HS26" },
    { EXT_CSD_HS_52, "HS52" },
    { EXT_CSD_DDR_52_1V8, "DDR52-1V8/3V" },
    { EXT_CSD_DDR_52_1V2, "DDR52-1V2" },
    { EXT_CSD_HS200_1V8, "HS200-1V8" },
    { EXT_CSD_HS200_1V2, "HS200-1V2" },
    { EXT_CSD_HS400_1V8, "HS400-1V8" },
    { EXT_CSD_HS400_1V2, "HS400-1V2" },
};

static const struct mmc_bit_name mmc_sec_feature_names[] = {
    { SEC_FEATURE_ERASE, "erase" },
    { SEC_FEATURE_BBM, "bad-block-mgmt" },
    { SEC_FEATURE_GC, "garbage-collect" },
    { SEC_FEATURE_SANITIZE, "sanitize" },
};

static void mmc_dump_bits(const char *label, u8 value, const struct mmc_bit_name *names,
                          u32 count) {
    printf(MMC_FIELD "0x%02x:", label, value);

    for (u32 i = 0; i < count; i++) {
        if (value & names[i].bit)
            printf(" %s", names[i].name);
    }

    printf("\n");
}

static void mmc_dump_ext_csd(struct mmc_dev *dev) {
    const u8 *ext_csd = dev->ext_csd;
    u8 rev            = ext_csd[EXT_CSD_REV];
    u8 device_type    = ext_csd[EXT_CSD_DEVICE_TYPE];
    u8 timing         = ext_csd[EXT_CSD_HS_TIMING];
    u32 sectors       = dev->sectors;
    u32 size_mib      = sectors / 2048;
    u32 boot_kib      = ext_csd[EXT_CSD_BOOT_SIZE_MULT] * 128;
    u32 rpmb_kib      = ext_csd[EXT_CSD_RPMB_SIZE_MULT] * 128;

    mmc_section("EXT_CSD");
    printf(MMC_FIELD "%u (%s)\n", "revision", rev, mmc_ext_csd_version(rev));
    mmc_dump_bits("device_type", device_type, mmc_speed_names, ARRAY_SIZE(mmc_speed_names));
    printf(MMC_FIELD "%u (%s)\n", "timing", timing, mmc_timing_name(timing));
    printf(MMC_FIELD "%u sectors, %u MiB\n", "user area", sectors, size_mib);
    printf(MMC_FIELD "%u KiB each\n", "boot areas", boot_kib);
    printf(MMC_FIELD "%u KiB\n", "RPMB area", rpmb_kib);
    mmc_section_end();
}

static void mmc_dump_partitions(struct mmc_dev *dev) {
    const u8 *ext_csd = dev->ext_csd;
    u8 part_config    = ext_csd[EXT_CSD_PART_CONFIG];
    u8 partitioning   = ext_csd[EXT_CSD_PART_SUPPORT];
    u32 access        = part_config & EXT_CSD_PART_ACCESS;
    u32 boot_part     = FIELD_GET(EXT_CSD_BOOT_PART, part_config);

    mmc_section("Partitions");
    printf(MMC_FIELD "0x%02x\n", "part_config", part_config);
    printf(MMC_FIELD "%u (%s)\n", "active part", access, mmc_part_name(access));
    printf(MMC_FIELD "%u (%s)\n", "boots from", boot_part, mmc_boot_part_name(boot_part));
    printf(MMC_FIELD "%s\n", "boot ack", part_config & EXT_CSD_BOOT_ACK ? "on" : "off");
    printf(MMC_FIELD "0x%02x\n", "partitioning", partitioning);
    mmc_section_end();
}

static void mmc_dump_write_erase(struct mmc_dev *dev) {
    const u8 *ext_csd = dev->ext_csd;
    // How many sectors can be written with reliable write on
    u8 rel_wr_sects = ext_csd[EXT_CSD_REL_WR_SEC_C];
    u8 wp_groups    = ext_csd[EXT_CSD_HC_WP_GRP_SIZE];
    u8 group_def    = ext_csd[EXT_CSD_ERASE_GROUP_DEF];
    u8 rst_n        = ext_csd[EXT_CSD_RST_N_FUNCTION];
    u8 sec_feature  = ext_csd[EXT_CSD_SEC_FEATURE];
    u32 erase_kib   = ext_csd[EXT_CSD_HC_ERASE_GRP_SIZE] * 512;

    mmc_section("Write and erase");
    printf(MMC_FIELD "%u sectors\n", "reliable write", rel_wr_sects);
    printf(MMC_FIELD "%u KiB\n", "erase group", erase_kib);
    printf(MMC_FIELD "%u erase groups\n", "wp group", wp_groups);
    printf(MMC_FIELD "%u\n", "erase group def", group_def);
    printf(MMC_FIELD "%s (0x%02x)\n", "rst_n", mmc_rst_n_name(rst_n), rst_n);
    mmc_dump_bits("sec_feature", sec_feature, mmc_sec_feature_names,
                  ARRAY_SIZE(mmc_sec_feature_names));
    mmc_section_end();
}

static void mmc_dump_life(struct mmc_dev *dev) {
    const u8 *ext_csd = dev->ext_csd;
    u8 pre_eol        = ext_csd[EXT_CSD_PRE_EOL_INFO];
    u8 life_a         = ext_csd[EXT_CSD_DEVICE_LIFE_A];
    u8 life_b         = ext_csd[EXT_CSD_DEVICE_LIFE_B];
    u32 used_a;
    u32 used_b;

    if (ext_csd[EXT_CSD_REV] < EXT_CSD_REV_5_0)
        return;

    used_a = life_a ? (life_a - 1) * 10 : 0;
    used_b = life_b ? (life_b - 1) * 10 : 0;

    mmc_section("Health");
    printf(MMC_FIELD "%s (0x%02x)\n", "pre EOL", mmc_eol_name(pre_eol), pre_eol);
    printf(MMC_FIELD "SLC %u%%, MLC %u%%\n", "life used", used_a, used_b);
    mmc_section_end();
}

void msdc_dump_regs(struct mmc_dev *dev) {
    u32 ps        = msdc_read32(dev, MSDC_PS);
    u32 cmd_level = FIELD_GET(MSDC_PS_CMD, ps);
    u32 dat_level = FIELD_GET(MSDC_PS_DAT, ps);

    mmc_section("Registers");

    for (u32 i = 0; i < ARRAY_SIZE(msdc_reg_list); i++) {
        const struct msdc_reg *reg = &msdc_reg_list[i];

        if (i % MMC_REGS_PER_LINE == 0)
            printf("[MMC]  ");

        printf(" %-11s %08x", reg->name, msdc_read32(dev, reg->off));

        if ((i + 1) % MMC_REGS_PER_LINE == 0)
            printf("\n");
    }

    if (ARRAY_SIZE(msdc_reg_list) % MMC_REGS_PER_LINE)
        printf("\n");

    printf(MMC_FIELD "%s\n", "CMD line", cmd_level ? "high" : "low");
    printf(MMC_FIELD "0x%02x%s\n", "DAT lines", dat_level, dat_level ? "" : " (all low)");
    mmc_section_end();
}

void mmc_dump_card(struct mmc_dev *dev) {
    u32 ext_csd_rev = dev->ext_csd ? dev->ext_csd[EXT_CSD_REV] : 0;

    printf("[MMC] ======== card dump ========\n");

    mmc_section("Controller");
    printf(MMC_FIELD "0x%08" PRIxPTR "\n", "base", dev->base);
    printf(MMC_FIELD "%s\n", "attached", dev->attached ? "yes" : "no");
    printf(MMC_FIELD "%s\n", "mode", mmc_xfer_name(dev->xfer_mode));
    printf(MMC_FIELD "%u\n", "bus width", dev->bus_width);
    printf(MMC_FIELD "%u\n", "block length", dev->blklen);
    printf(MMC_FIELD "%u\n", "RCA", dev->rca);
    mmc_section_end();

    msdc_dump_regs(dev);
    mmc_dump_cid(dev, ext_csd_rev);
    mmc_dump_csd(dev);

    if (dev->ext_csd) {
        mmc_dump_ext_csd(dev);
        mmc_dump_partitions(dev);
        mmc_dump_write_erase(dev);
        mmc_dump_life(dev);
    } else {
        mmc_section("EXT_CSD not available");
        mmc_section_end();
    }

    printf("[MMC] ===========================\n");
}
