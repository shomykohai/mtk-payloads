/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <types.h>
#include <drivers/timer.h>

#ifndef CONFIG_SW_TIMER_1US_ITERS
#define CONFIG_SW_TIMER_1US_ITERS (100)
#endif

#define SW_1MS_TICK      ((u32)1000)
#define SW_MAX_MS_TIMEOUT (0xFFFFFFFF / SW_1MS_TICK)

static u32 soft_ticks;

static void sw_delay_1us(void) {
    for (volatile u32 i = 0; i < CONFIG_SW_TIMER_1US_ITERS; i++)
        ;

    soft_ticks++;
}

void timer_set_base(uptr base) {
    UNUSED(base);
}

uptr timer_get_base(void) {
    return 0;
}

void timer_init(bool start) {
    UNUSED(start);

    soft_ticks = 0;
}

u32 timer_get_tick(void) {
    sw_delay_1us();

    return soft_ticks;
}

bool timer_timeout_tick(u32 start_tick, u32 timeout_tick) {
    u32 cur_tick = timer_get_tick();
    u32 elapsed_tick;

    if (cur_tick >= start_tick)
        elapsed_tick = cur_tick - start_tick;
    else
        elapsed_tick = (0xFFFFFFFF - start_tick) + cur_tick;

    return elapsed_tick >= timeout_tick;
}

u32 timer_tick2time_us(u32 tick) {
    return tick;
}

u32 timer_tick2time_ms(u32 tick) {
    return ((tick + (SW_1MS_TICK - 1)) / SW_1MS_TICK);
}

u32 timer_time2tick_us(u32 time_us) {
    return time_us;
}

u32 timer_time2tick_ms(u32 time_ms) {
    if (time_ms > SW_MAX_MS_TIMEOUT)
        return 0xFFFFFFFF;

    return time_ms * SW_1MS_TICK;
}

void timer_busy_wait_us(u32 time_us) {
    while (time_us--)
        sw_delay_1us();
}

void timer_busy_wait_ms(u32 time_ms) {
    while (time_ms--)
        timer_busy_wait_us(1000);
}

void mdelay(u32 time_ms) {
    timer_busy_wait_ms(time_ms);
}

void udelay(u32 time_us) {
    timer_busy_wait_us(time_us);
}
