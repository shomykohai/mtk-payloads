/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#ifndef TIMER_H
#define TIMER_H

#include <types.h>
#include <mmio.h>

void timer_set_base(uptr base);
uptr timer_get_base(void);
void timer_init(bool start);
u32 timer_get_tick(void);
bool timer_timeout_tick(u32 start_tick, u32 timeout_tick);
u32 timer_tick2time_us(u32 tick);
u32 timer_tick2time_ms(u32 tick);
u32 timer_time2tick_us(u32 time_us);
u32 timer_time2tick_ms(u32 time_ms);
void timer_busy_wait_us(u32 time_us);
void timer_busy_wait_ms(u32 time_ms);
void mdelay(u32 time_ms);
void udelay(u32 time_us);

#define TIMER_POLL_OK      (0)
#define TIMER_POLL_TIMEOUT (-1)

#define timer_poll(addr, val, cond, timeout_us)                               \
    ({                                                                        \
        u32 __start = timer_get_tick();                                       \
        u32 __ticks = timer_time2tick_us(timeout_us);                         \
        int __ret = TIMER_POLL_OK;                                            \
        for (;;) {                                                            \
            (val) = readl_relaxed(addr);                                      \
            if (cond)                                                         \
                break;                                                        \
            if (timer_timeout_tick(__start, __ticks)) {                       \
                __ret = TIMER_POLL_TIMEOUT;                                   \
                break;                                                        \
            }                                                                 \
        }                                                                     \
        __ret;                                                                \
    })

#define timer_poll_while(addr, val, cond, timeout_us)                         \
    timer_poll((addr), (val), !(cond), (timeout_us))

#define timer_poll_when(addr, mask, expected, timeout_us)                     \
    ({                                                                        \
        u32 __v;                                                              \
        timer_poll((addr), __v, ((__v) & (mask)) == (expected), (timeout_us));\
    })

#endif // TIMER_H
