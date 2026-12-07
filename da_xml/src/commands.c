/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <lib/xml.h>
#include <types.h>
#include <lib/debug.h>
#include <crypto/sej.h>
#include <mmio.h>
#include <drivers/uart.h>
#include <drivers/timer.h>
#include <crypto/tzcc.h>
#include <crypto/key_derive.h>
#include <drivers/rpmb.h>
#include <drivers/rpmb_mmc.h>
#include <da.h>
#include <protocol_functions.h>
#include <init.h>
#include <commands.h>
#include <lib/nanoprintf.h>

#ifdef __aarch64__

#include <crypto/ssr/ssr.h>

#endif

volatile da_ctx_t g_da_ctx;

typedef struct {
    const char *name;
    int val;
} enum_map_t;

static int parse_enum(const char *str, const enum_map_t *map, size_t count, int default_val) {
    if (!str) return default_val;
    for (size_t i = 0; i < count; i++) {
        if (strcmp(str, map[i].name) == 0) return map[i].val;
    }
    return default_val;
}

static const enum_map_t key_id_map[] = {
    {"SW_KEY", AES_SW_KEY}, {"SwKey", AES_SW_KEY},
    {"HW_KEY", AES_HW_KEY}, {"HwKey", AES_HW_KEY},
    {"HW_WRAPPED_KEY", AES_HW_WRAP_KEY}, {"HwWrappedKey", AES_HW_WRAP_KEY},
    {"RID_KEY", AES_RID_KEY}, {"RidKey", AES_RID_KEY},
    {"CUSTOM_KEY", AES_CUSTOM_KEY}, {"CustomKey", AES_CUSTOM_KEY},
};

static const enum_map_t key_sz_map[] = {
    {"KEY_128", AES_KEY_128}, {"Key128", AES_KEY_128},
    {"KEY_192", AES_KEY_192}, {"Key192", AES_KEY_192},
    {"KEY_256", AES_KEY_256}, {"Key256", AES_KEY_256},
};


int cmd_ack(struct com_channel_struct *channel, const char*) {
    int status = STATUS_OK;
    const char *target_file = "ack.xml";
    char ack_xml[512];

    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    int len = npf_snprintf(ack_xml, sizeof(ack_xml),
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<ack>"
        "<status>OK</status>"
        "<cmd_list>0x%08x</cmd_list>"
        "<err_msg>0x%08x</err_msg>"
        "<malloc>0x%08x</malloc>"
        "<free>0x%08x</free>"
        "<msdc_base>0x%08x</msdc_base>"
        "<ufshci_base>0x%08x</ufshci_base>"
        "</ack>",
        (unsigned int)PTR_TABLE.cmd_list,
        (unsigned int)PTR_TABLE.err_msg,
        (unsigned int)PTR_TABLE.malloc,
        (unsigned int)PTR_TABLE.free,
        (unsigned int)PTR_TABLE.msdc_base,
        (unsigned int)PTR_TABLE.ufshci_base
    );

    status = upload(channel, target_file, ack_xml, (u32)len, "ACK");

    return status;
}

int cmd_da_ctx(struct com_channel_struct *channel, const char* xml) {
    int status = STATUS_OK;
    xml_parser_t tree;

    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    XML_LOAD(tree, xml, "da/arg/tzcc_base", "da/arg/ssr_base",
                        "da/arg/usb_log", "da/arg/storage",
                        "da/arg/da2_base", "da/arg/da2_size", NULL);

    uintptr_t tzcc_base = XML_ATOULL(tree, "da/arg/tzcc_base");
    u32 da2_addr  = XML_ATOULL(tree, "da/arg/da2_base");
    u32 da2_size   = XML_ATOULL(tree, "da/arg/da2_size");
    const char* storage = XML_TEXT(tree, "da/arg/storage");
    bool usb_log = XML_IS_YES(tree, "da/arg/usb_log");

#ifdef __aarch64__
    uintptr_t ssr_base = XML_ATOULL(tree, "da/arg/ssr_base");
    ssr_set_base(ssr_base);
#endif

    tzcc_set_base(tzcc_base);

    if (usb_log) {
        printf("Enabling USB logging\n");
        da_log_register(channel);
    }

    printf("TZCC base: 0x%08" PRIx32 "\n", tzcc_base);

    storage_type storage_type_enum;
    if (strncmp(storage, "EMMC", 4) == 0) {
        struct mmc_dev dev = {0};

        printf("Storage type: eMMC\n");
        storage_type_enum = STORAGE_EMMC;
        if (!PTR_TABLE.msdc_base || mmc_init(&dev, PTR_TABLE.msdc_base, MMC_INIT_ATTACH))
            storage_type_enum = STORAGE_UNKNOWN;
    } else {
        printf("Unsupported storage type in DA context: %s\n", storage);
        storage_type_enum = STORAGE_UNKNOWN;
    }

    g_da_ctx = (da_ctx_t){
        .tzcc_base = tzcc_base,
        .da2_addr = da2_addr,
        .da2_size = da2_size,
        .storage = storage_type_enum,
        .usb_log = usb_log,
    };

    printf("DA context setup complete!\n");

    return status;
}

int cmd_readmem(struct com_channel_struct *channel, const char* xml) {
    int status = STATUS_OK;
    const char *target_file = "readmem.bin";
    xml_parser_t tree;
    uintptr_t address;
    u32 length;

    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    XML_LOAD(tree, xml, "da/arg/address", "da/arg/length", NULL);

    address = XML_ATOULL(tree, "da/arg/address");
    length = XML_ATOULL(tree, "da/arg/length");

    printf("ReadMem: address=0x%08lx length=0x%08x\n", address, length);

    status = upload(channel, target_file, (const char*)address, length, "memory read");

    return status;
}

int cmd_writemem(struct com_channel_struct *channel, const char* xml) {
    int status = STATUS_OK;
    const char *source_file = "writemem.bin";
    xml_parser_t tree;
    char *address;
    u32 length;

    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    XML_LOAD(tree, xml, "da/arg/address", "da/arg/length", NULL);

    address = (char *)(uintptr_t)XML_ATOULL(tree, "da/arg/address");
    length = XML_ATOULL(tree, "da/arg/length") + 4; // +4 or download fails on '*pdata_len <= total_length'

    printf("WriteMem: address=0x%08lx length=0x%08x\n", (uintptr_t)address, length);

    status = download(channel, source_file, &address, &length, "memory write");

    return status;
}

int cmd_readregister(struct com_channel_struct *channel, const char *xml) {
    int status = STATUS_OK;
    const char *target_file = "readreg.bin";
    xml_parser_t tree;
    uintptr_t address;
    char read_reg_xml[128];

    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    XML_LOAD(tree, xml, "da/arg/address", NULL);

    address = XML_ATOULL(tree, "da/arg/address");

    printf("ReadRegister: address=0x%08" PRIxPTR "\n", address);

    u32 value = readl(address);

    u32 len = npf_snprintf(read_reg_xml, sizeof(read_reg_xml),
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<register>"
        "<address>0x%08" PRIxPTR "</address>"
        "<value>0x%08" PRIx32 "</value>"
        "</register>",
        address, value
    );

    status = upload(channel, target_file, read_reg_xml, len, "register read");

    return status;
}

int cmd_writeregister(struct com_channel_struct *channel, const char *xml) {
    (void)channel;
    int status = STATUS_OK;
    xml_parser_t tree;
    uintptr_t address;
    u32 value;

    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    XML_LOAD(tree, xml, "da/arg/address", "da/arg/value", NULL);

    address = XML_ATOULL(tree, "da/arg/address");
    value = XML_ATOULL(tree, "da/arg/value");

    printf("WriteRegister: address=0x%08lx value=0x%08x\n", address, value);

    writel(value, address);

    return status;
}

int cmd_key_derive(struct com_channel_struct *channel, const char *xml) {
    int status = STATUS_OK;
    u32 key_length = 0x20;
    u8 key[32] __attribute__((aligned(16))) = {0};
    char key_hex[65] = {0};

    u8 label[32] = {0};
    u8 salt[32] = {0};
    u32 label_len = 0;
    u32 salt_len = 0;

    xml_parser_t tree;
    const char *key_type_str = NULL;
    const char *key_len_str = NULL;
    const char *label_str = NULL;
    const char *salt_str = NULL;

    char key_derive_xml[256];
    const char *key_derive_fmt =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<key>"
        "<type>%s</type>"
        "<status>%d</status>"
        "<result>%s</result>"
        "</key>";

    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    XML_LOAD(tree, xml, "da/arg", NULL);

    key_type_str = XML_TEXT(tree, "da/arg/key_type");
    key_len_str  = XML_TEXT(tree, "da/arg/key_length");

    if (key_len_str != NULL) {
        key_length = (u32)atoul(key_len_str);
    }

    if (key_length > sizeof(key) || (key_length != 0x10 && key_length != 0x20 && key_length != 0x18)) {
        printf("%s: Invalid key output length 0x%" PRIx32 "\n", __func__, key_length);
        set_error_msg("Invalid key derive output length");
        status = STATUS_ERR;
        goto out;
    }

    if (key_type_str != NULL && strcmp(key_type_str, "INPUT") == 0) {
        label_str = XML_TEXT(tree, "da/arg/label");
        salt_str  = XML_TEXT(tree, "da/arg/salt");


        if (label_str != NULL) {
            label_len = hex_to_bytes(label_str, label, sizeof(label));
        }
        if (salt_str != NULL) {
            salt_len = hex_to_bytes(salt_str, salt, sizeof(salt));
        }

        if (label_len > sizeof(label) || salt_len > sizeof(salt)) {
            printf("%s: label_len (%" PRIu32 ") or salt_len (%" PRIu32 ") exceeds max 32\n",
                   __func__, label_len, salt_len);
            set_error_msg("Invalid label or salt length");
            status = STATUS_ERR;
            goto out;
        }

        status = key_derive_input(label, label_len, salt, salt_len, key, key_length);

    } else {
        KeyType key_type = key_type_from_str(key_type_str);

        printf("Deriving key of type %s (%d)\n", key_type_str ? key_type_str : "NULL", key_type);
        status = (int)key_derive(key_type, key, key_length);
    }

    if (status == STATUS_OK) {
        bytes_to_hex(key, key_length, key_hex);
    }

    u32 len = npf_snprintf(
        key_derive_xml, sizeof(key_derive_xml),
        key_derive_fmt,
        key_type_str ? key_type_str : "UNKNOWN",
        status,
        key_hex
    );

    status = upload(channel, "derived_key.xml", key_derive_xml, len, "derived key result");

out:
    return status;
}

int cmd_sej_aes(struct com_channel_struct *channel, const char* xml) {
    // V6 can handle it
    #define AES_MAX_LEN 0x800000

    int status = STATUS_OK;
    const char *source_file = "sej_aes.bin";
    u32 data_length = 0;
    void* data_buf = NULL;
    xml_parser_t tree;
    bool anti_clone;
    bool encrypt;
    sej_param_t params = {0};

    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    XML_LOAD(tree, xml, "da/arg/encrypt", "da/arg/ac", NULL);

    encrypt    = XML_IS_YES(tree, "da/arg/encrypt");
    anti_clone = XML_IS_YES(tree, "da/arg/ac");

    params.mode = XML_IS_YES(tree, "da/arg/cbc") ? AES_CBC_MODE : AES_ECB_MODE;
    params.key_id= parse_enum(XML_TEXT(tree, "da/arg/key_id"), key_id_map, sizeof(key_id_map)/sizeof(key_id_map[0]), AES_SW_KEY);
    params.key_sz     = parse_enum(XML_TEXT(tree, "da/arg/key_size"), key_sz_map, sizeof(key_sz_map)/sizeof(key_sz_map[0]), AES_KEY_256);

    printf("SEJ AES: encrypt=%d anti_clone=%d\n", encrypt, anti_clone);

    status = download(channel, source_file, (char**)&data_buf, &data_length, "SEJ AES data");

    params.length = data_length;
    params.anti_clone = anti_clone;
    params.encrypt = encrypt;

    printf("SEJ AES: download status=%d data_buf=%p data_length=0x%08x\n",
        status, data_buf, data_length);

    if (status != STATUS_OK) {
        printf("SEJ AES: download failed\n");
        goto free;
    }

    if (data_length > AES_MAX_LEN) {
        printf("SEJ AES: rejecting data_length=0x%08x > AES_MAX_LEN=0x%08x\n",
            data_length, AES_MAX_LEN);

        set_error_msg("SEJ AES data length exceeds maximum allowed");
        status = STATUS_ERR;
        goto end;
    }

    sej_aes(data_buf, data_buf, params);

    status = upload(channel, source_file, (const char*)data_buf, data_length, "SEJ AES result");

    printf("SEJ AES: upload status=%d\n", status);

free:
    if (data_buf)
        free(data_buf);
end:
    printf("SEJ AES: done, status=%d\n", status);
    return status;
}

int cmd_rpmb_init(struct com_channel_struct *channel, const char *xml) {
    (void)channel;

    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    int status = STATUS_OK;
    xml_parser_t tree;

    u32 rpmb_part;
    u8 rpmbkey[32];
    const char *key_hex;

    XML_LOAD(tree, xml, "da/arg/partition", "da/arg/key", NULL);

    rpmb_part = XML_ATOULL(tree, "da/arg/partition");
    key_hex   = XML_TEXT(tree, "da/arg/key");

    printf("RPMB Init: partition=%u\n", rpmb_part);

    if (g_da_ctx.storage == STORAGE_UNKNOWN) {
        printf("Storage type unknown, cannot initialize RPMB!\n");
        set_error_msg("Storage type unknown, cannot initialize RPMB");
        status = STATUS_ERR;
        goto end;
    }

    if (rpmb_is_initialized(rpmb_part)) {
        printf("RPMB partition %u already initialized! Skipping\n", rpmb_part);
        goto end;
    }

    if (strlen(key_hex) != 64) {
        printf("RPMB key must be 64 hex chars (32 bytes)\n");
        set_error_msg("RPMB key must be 64 hex chars (32 bytes)");
        status = STATUS_ERR;
        goto end;
    }

    if (hex_to_bytes(key_hex, rpmbkey, sizeof(rpmbkey)) < 0) {
        printf("Invalid RPMB key format\n");
        set_error_msg("Invalid RPMB key format");
        status = STATUS_ERR;
        goto end;
    }

    printf("Setting RPMB key for partition %u\n", rpmb_part);
    rpmb_set_key(rpmb_part, rpmbkey);

    printf("Initializing RPMB partition %u\n", rpmb_part);
    if (rpmb_init(rpmb_part) < 0) {
        printf("RPMB initialization failed\n");
        set_error_msg("RPMB initialization failed");
        status = STATUS_ERR;
    }

end:
    return status;
}

int cmd_rpmb_read(struct com_channel_struct *channel, const char *xml) {
    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    int status = STATUS_OK;
    xml_parser_t tree;
    u32 rpmb_part;
    u32 start_sector;
    u32 sector_count;

    XML_LOAD(tree, xml, "da/arg/partition", "da/arg/start_sector", "da/arg/sectors_count", NULL);

    rpmb_part = (u32)XML_ATOULL(tree, "da/arg/partition");
    start_sector = (u32)XML_ATOULL(tree, "da/arg/start_sector");
    sector_count = (u32)XML_ATOULL(tree, "da/arg/sectors_count");

    if (g_da_ctx.storage == STORAGE_UNKNOWN) {
        printf("Storage type unknown, cannot read RPMB!\n");
        set_error_msg("Storage type unknown, cannot read RPMB");
        status = STATUS_ERR;
        goto end;
    }

    u32 data_len = sector_count * RPMB_DATA_SZ;
    printf("RPMB: Reading 0x%" PRIx32 " bytes from partition %u, starting at sector %u\n", data_len, rpmb_part, start_sector);

    struct rpmb_stream_ctx rctx = { .rpmb_part = rpmb_part, .start_sector = start_sector };

    status = upload_stream(channel, "rpmb_read.bin", data_len, 0, rpmb_read_stream_cb, &rctx, "RPMB Read");

    if (status == STATUS_OK) {
        printf("Finished reading RPMB\n");
    } else {
        printf("RPMB read failed with error %d\n", status);
        set_error_msg("RPMB read failed");
        status = STATUS_ERR;
    }

end:
    return status;
}

int cmd_rpmb_write(struct com_channel_struct *channel, const char *xml) {
    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    int status = STATUS_OK;
    xml_parser_t tree;
    u32 rpmb_part;
    u32 start_sector;
    u32 sector_count;

    XML_LOAD(tree, xml, "da/arg/partition", "da/arg/start_sector", "da/arg/sectors_count", NULL);

    rpmb_part = (u32)XML_ATOULL(tree, "da/arg/partition");
    start_sector = (u32)XML_ATOULL(tree, "da/arg/start_sector");
    sector_count = (u32)XML_ATOULL(tree, "da/arg/sectors_count");

    if (g_da_ctx.storage == STORAGE_UNKNOWN) {
        printf("Storage type unknown, cannot write RPMB!\n");
        set_error_msg("Storage type unknown, cannot write RPMB");
        status = STATUS_ERR;
        goto end;
    }

    if (rpmb_is_initialized(rpmb_part) == false) {
        printf("RPMB partition %u not initialized!\n", rpmb_part);
        set_error_msg("RPMB partition not initialized");
        status = STATUS_ERR;
        goto end;
    }

    u32 data_len = sector_count * RPMB_DATA_SZ;
    printf("RPMB: Writing 0x%" PRIx32 " bytes to partition %u, starting at sector %u\n", data_len, rpmb_part, start_sector);

    struct rpmb_stream_ctx rctx = { .rpmb_part = rpmb_part, .start_sector = start_sector };

    status = download_stream(channel, "rpmb_write.bin", RPMB_WRITE_CHUNK, rpmb_write_stream_cb, &rctx, "RPMB Write");

    if (status == STATUS_OK) {
        printf("Finished writing RPMB\n");
    } else {
        printf("RPMB write failed with error %d\n", status);
        set_error_msg("RPMB write failed");
        status = STATUS_ERR;
    }

end:
    return status;
}

int cmd_rpmb_info(struct com_channel_struct *channel, const char *xml) {
    (void)xml;

    printf("\n\n*** Enter [%s] Cmd ***\n\n", __func__);

    clear_error_msg();

    int status = STATUS_OK;
    struct rpmb_info info;
    u32 regions;
    u32 total;
    u32 wc;

    if (g_da_ctx.storage == STORAGE_UNKNOWN) {
        printf("Storage type unknown, cannot read RPMB!\n");
        set_error_msg("Storage type unknown, cannot read RPMB");
        status = STATUS_ERR;
        goto end;
    }

    if (rpmb_get_info(&info)) {
        printf("RPMB info unavailable\n");
        set_error_msg("RPMB partition not initialized");
        status = STATUS_ERR;
        goto end;
    }

    regions = info.region_count;
    total   = (u32)info.total_size;
    wc      = info.region[0].write_counter;

    printf("RPMB Region count: %" PRIu32 "\n", regions);
    printf("RPMB Total size: %" PRIu32 "\n", total);
    printf("RPMB region 0 write counter: %" PRIu32 "\n", wc);

    status = upload(channel, "rpmb_info.bin", (const char *)&info, sizeof(info), "RPMB info");

end:
    return status;
}
