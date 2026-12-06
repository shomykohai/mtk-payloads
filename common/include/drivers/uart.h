/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#ifndef UART_H
#define UART_H

#include <types.h>

#define DEFAULT_UART_BASE 0x11002000

#define UART_RBR            0x00
#define UART_THR            0x00
#define UART_IER            0x04
#define UART_IIR            0x08
#define UART_LCR            0x0C
#define UART_MCR            0x10
#define UART_LSR            0x14
#define UART_MSR            0x18
#define UART_SCR            0x1C

#define UART_LSR_DR         (1 << 0)
#define UART_LSR_THRE       (1 << 5)
#define UART_LSR_TEMT       (1 << 6)

void uart_set_base(uptr base);
uptr uart_get_base(void);

void uart_putc(int ch);
void uart_puts(const char *s);
void uart_flush(void);
int uart_getc(void);
int uart_getc_nowait(void);
bool uart_tstc(void);

int uart_gets(char *buf, size_t size);

#endif //UART_H
