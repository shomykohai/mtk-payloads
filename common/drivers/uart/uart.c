/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <mmio.h>
#include <drivers/uart.h>

#ifndef CONFIG_UART_BASE
#define CONFIG_UART_BASE DEFAULT_UART_BASE
#endif

volatile uptr uart_base = CONFIG_UART_BASE;

static inline u32 uart_read32(u32 off) {
    return readl_relaxed(uart_base + off);
}

static inline void uart_write32(u32 off, u32 val) {
    writel_relaxed(val, uart_base + off);
}

void uart_set_base(uptr base) {
    uart_base = base;
}

uptr uart_get_base(void) {
    return uart_base;
}

static void uart_putb(int ch) {
    while (!(uart_read32(UART_LSR) & UART_LSR_THRE));

    uart_write32(UART_THR, (u32)ch & 0xFF);
}

void uart_putc(int ch) {
    if (ch == '\n')
        uart_putb('\r');

    uart_putb(ch);
}

void uart_puts(const char *s) {
    if (!s)
        return;

    while (*s)
        uart_putc(*s++);
}

void uart_flush(void) {
    while (!(uart_read32(UART_LSR) & UART_LSR_TEMT));
}

bool uart_tstc(void) {
    return (uart_read32(UART_LSR) & UART_LSR_DR) != 0;
}

int uart_getc(void) {
    while (!uart_tstc());

    return (int)(uart_read32(UART_RBR) & 0xFF);
}

int uart_getc_nowait(void) {
    if (!uart_tstc())
        return -1;

    return (int)(uart_read32(UART_RBR) & 0xFF);
}

int uart_gets(char *buf, size_t size) {
    size_t len = 0;

    if (!buf || size == 0)
        return -1;

    while (len + 1 < size) {
        int ch = uart_getc();

        if (ch == '\r' || ch == '\n') {
            uart_putc('\n');
            break;
        }

        if (ch == '\b' || ch == 0x7F) {
            if (len > 0) {
                len--;
                uart_puts("\b \b");
            }
            continue;
        }

        buf[len++] = (char)ch;
        uart_putc(ch);
    }

    buf[len] = '\0';
    return (int)len;
}
