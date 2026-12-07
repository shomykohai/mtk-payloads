/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#ifndef DA_X_INIT_H
#define DA_X_INIT_H

#include <hal.h>
#include <types.h>

extern volatile pointer_table_t PTR_TABLE;
extern int (*volatile register_device_ctrl)(u32 ctrl_code, HHANDLE handle);

u32 platform_init(void);

#endif // DA_X_INIT_H
