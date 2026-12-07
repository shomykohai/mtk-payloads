/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <lib/debug.h>
#include <drivers/timer.h>
#include <drivers/uart.h>
#include <crypto/sej.h>
#include <init.h>
#include <hal.h>
#include <protocol.h>

int (*volatile register_device_ctrl)(u32 ctrl_code, HHANDLE handle);

__attribute__((used, section(".pointer_table")))
volatile pointer_table_t PTR_TABLE = {
    .magic = PTR_TABLE_MAGIC,

    .uart_base               = 0x00000000,
    .sej_base                = 0x00000000,
    .register_device_ctrl    = 0x00000000,
    .malloc                  = 0x00000000,
    .free                    = 0x00000000,
    .msdc_base               = 0x00000000,
    .ufshci_base             = 0x00000000,
};

u32 platform_init(void) {
    if (PTR_TABLE.magic != PTR_TABLE_MAGIC)
        return 1;

    register_device_ctrl = (void *)(uptr)PTR_TABLE.register_device_ctrl;
    malloc               = (void *)(uptr)PTR_TABLE.malloc;
    free                 = (void *)(uptr)PTR_TABLE.free;

    uart_set_base(PTR_TABLE.uart_base);
    timer_set_base(PTR_TABLE.sej_base);
    sej_set_base(PTR_TABLE.sej_base);

    timer_init(true);
    sej_init();

    printf_register_cb(uart_putc);

    return 0;
}
