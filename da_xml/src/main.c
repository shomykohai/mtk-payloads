/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <types.h>
#include <protocol_functions.h>
#include <commands.h>
#include <init.h>
#include <logo.h>

extern u8 __bss_start[], __bss_end[];

static struct dagent_cmd cmds[] = {
    { .version = "1", .str_id = CMD_ACK,           .handle = cmd_ack },
    { .version = "1", .str_id = CMD_DA_CTX,        .handle = cmd_da_ctx },
    { .version = "1", .str_id = CMD_READMEM,       .handle = cmd_readmem },
    { .version = "1", .str_id = CMD_WRITEMEM,      .handle = cmd_writemem },
    { .version = "1", .str_id = CMD_READREGISTER,  .handle = cmd_readregister },
    { .version = "1", .str_id = CMD_WRITEREGISTER, .handle = cmd_writeregister },
    { .version = "1", .str_id = CMD_KEY_DERIVE,    .handle = cmd_key_derive },
    { .version = "1", .str_id = CMD_SEJ,           .handle = cmd_sej_aes },
    { .version = "1", .str_id = CMD_RPMB_INIT,     .handle = cmd_rpmb_init },
    { .version = "1", .str_id = CMD_RPMB_READ,     .handle = cmd_rpmb_read },
    { .version = "1", .str_id = CMD_RPMB_WRITE,    .handle = cmd_rpmb_write },
    { .version = "1", .str_id = CMD_RPMB_INFO,     .handle = cmd_rpmb_info },
};

__attribute__((section(".text.main"))) int main(void) {
    memset(__bss_start, 0, __bss_end - __bss_start);

    if (platform_init()) {
        goto out;
    }

    // BANNER TIME!!!
    printf(banner);
    printf("> Built at %s %s\n\n", __DATE__, __TIME__);

    printf("> Registering commands...\n");

    for (u32 i = 0; i < ARRAY_SIZE(cmds); i++)
        register_major_command(&cmds[i]);

    printf("\nAll done! See you on the other side :)\n\n\n");

out:
    return 0;
}
