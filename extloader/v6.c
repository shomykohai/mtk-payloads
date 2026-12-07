/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 * SPDX-FileCopyrightText: 2025-2026 Shomy
 */

#include <stdint.h>
#include <stddef.h>

#define STATUS_OK 0x00000000
#define EXT_ADDR ((uintptr_t)0x68000000)
#define XML_CMD "<?xml version=\"1.0\" encoding=\"utf-8\"?><host><version>1.0</version>" \
                "<command>CMD:DOWNLOAD-FILE</command><arg><checksum>CHK_NO</checksum>" \
                "<info>ext</info><source_file>ext</source_file>" \
                "<packet_length>0x200000</packet_length></arg></host>"

typedef struct com_channel_struct com_channel_struct;

struct com_channel_struct {
    int (*read)(uint8_t* buffer, uint32_t* length);
    int (*write)(uint8_t* buffer, uint32_t length);
    int (*log_to_pc)(const uint8_t* buffer, uint32_t length);
    int (*log_to_uart)(const uint8_t* buffer, uint32_t length);
};

extern __attribute__((visibility("hidden"))) uintptr_t __bss_start[];
extern __attribute__((visibility("hidden"))) uintptr_t __bss_end[];

static uintptr_t xml_hex(const char *xml, const char *tag);

__attribute__((section(".text.start"))) int cmd_boot_to(struct com_channel_struct* channel, const char* xml) {
    uintptr_t *dst = __bss_start;
    while (dst < __bss_end) {
        *dst++ = 0;
    }

    __attribute__((aligned(16))) char buf[16];
    uint32_t xfered = 0, total_length = 0, chunk;

    uintptr_t at = xml_hex(xml, "<at_address>");

    if (!at)
        at = EXT_ADDR;

    channel->write((uint8_t *)XML_CMD, sizeof(XML_CMD));

    chunk = 16; channel->read((uint8_t *)buf, &chunk);
    chunk = 16; channel->read((uint8_t *)buf, &chunk);

    for (char *p = buf + 3, *end = buf + sizeof(buf); p < end && *p >= '0' && *p <= '9'; p++) {
        total_length = total_length * 10 + (uint32_t)(*p - '0');
    }

    goto entry;
    while (xfered < total_length) {
        channel->read((uint8_t *)(at + xfered), &chunk);
        xfered += chunk;
entry:
        channel->write((uint8_t *)"OK", 3);
        if (xfered >= total_length) break;

        chunk = 16;
        channel->read((uint8_t *)buf, &chunk);
        channel->write((uint8_t *)"OK", 3);

        chunk = total_length - xfered;
        if (chunk > 0x200000) chunk = 0x200000;
    }

    int status = STATUS_OK;
    ((void(*)(void*))at)(channel);
    return status;
}

static uintptr_t xml_hex(const char *xml, const char *tag) {
    for (; *xml; xml++) {
        const char *p = xml, *t = tag;
        uintptr_t val = 0;

        while (*t && *p == *t) {
            p++;
            t++;
        }

        if (*t)
            continue;

        for (p += 2;; p++) {
            char c = *p | 0x20;

            if (c >= '0' && c <= '9')
                c -= '0';
            else if (c >= 'a' && c <= 'f')
                c -= 'a' - 10;
            else
                return val;

            val = val << 4 | c;
        }
    }

    return 0;
}
