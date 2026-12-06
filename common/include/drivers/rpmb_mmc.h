/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#ifndef RPMB_MMC_H
#define RPMB_MMC_H

#include <drivers/rpmb.h>
#include <drivers/mmc.h>

#define RPMB_PROGRAM_KEY       1
#define RPMB_GET_WRITE_COUNTER 2
#define RPMB_WRITE_DATA        3
#define RPMB_READ_DATA         4
#define RPMB_RESULT_READ       5

int rpmb_mmc_setup(void *(*mmc_get_card)(int id));
int rpmb_mmc_setup_dev(struct mmc_dev *dev);

struct mmc_dev *rpmb_mmc_get_dev(void);

int rpmb_mmc_init(u32 part, u8 *rpmb_key);
bool rpmb_mmc_is_initialized(u32 part);
int rpmb_mmc_read(u32 part, u32 address, u8 *data);
int rpmb_mmc_read_blocks(u32 part, u32 address, u32 blocks, u8 *data);
int rpmb_mmc_write(u32 part, u32 address, u8 *data, const u8 *rpmb_key);
int rpmb_mmc_write_blocks(u32 part, u32 address, u32 blocks, u8 *data, const u8 *rpmb_key);
int rpmb_mmc_program_key(u32 part, const u8 *rpmb_key);
int rpmb_mmc_get_write_counter(u32 part, u32 *counter);
int rpmb_mmc_get_info(struct rpmb_info *out);
int rpmb_mmc_begin(u32 part);
int rpmb_mmc_end(u32 part);

int rpmb_mmc_read_counter(struct mmc_dev *dev, struct rpmb_frame *frame);
int rpmb_mmc_read_result(struct mmc_dev *dev, struct rpmb_frame *frame);

#endif /* RPMB_MMC_H */
