/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#ifndef DA_XML_PROTOCOL_FUNCTIONS_H
#define DA_XML_PROTOCOL_FUNCTIONS_H

#include <types.h>
#include <lib/libc.h>
#include <lib/debug.h>
#include <lib/stream.h>
#include <lib/xml.h>

#define PTR_TABLE_MAGIC 0x54525450

typedef struct __attribute__((packed)) pointer_table_t {
    u32 magic;
    u32 uart_base;
    u32 sej_base;
    u32 msdc_base;
    u32 ufshci_base;
    u32 cmd_list;
    u32 err_msg;
    u32 malloc;
    u32 free;
} pointer_table_t;

struct com_channel_struct {
  int (*read)(u8 *buffer, u32 *length);
  int (*write)(u8 *buffer, u32 length);
  int (*log_to_pc)(const u8 *buffer, u32 length);
  int (*log_to_uart)(const u8 *buffer, u32 length);
};

#define STATUS_OK (0x00000000)
#define STATUS_ERR (0xC0010001)

typedef int (*HHANDLE)(struct com_channel_struct* /* channel */, const char* /* xml */);

struct dagent_cmd {
    struct dagent_cmd *next;
    const char *version;
    const char *str_id;
    u32 sec_support;
    HHANDLE handle;
};

// Protocol functions
void register_major_command(struct dagent_cmd *cmd);
void clear_error_msg(void);
void set_error_msg(const char *fmt, ...);
int download(struct com_channel_struct *channel, const char *filename, char **data_buf, u32 *data_len, const char *desc);
int upload(struct com_channel_struct *channel, const char *filename, const char *data_buf, u32 data_len, const char *desc);
int download_stream(struct com_channel_struct *channel, const char *filename, u32 chunk_size, data_stream_cb cb, void *ctx, const char *desc);
int upload_stream(struct com_channel_struct *channel, const char *filename, u32 size, u32 chunk_size, data_stream_cb cb, void *ctx, const char *desc);

// DA logging - registers the channel globally and hooks up printf -> log_to_pc
void da_log_register(struct com_channel_struct *channel);

// Memory
void *malloc(size_t size);
extern void (*volatile free)(void *ptr);

extern struct com_channel_struct *global_channel;

#endif //DA_XML_PROTOCOL_FUNCTIONS_H
