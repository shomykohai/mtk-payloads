/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy
 */

#include <drivers/timer.h>
#include <mmio.h>

#ifndef CONFIG_APXGPT_TIMER_NUM
#define CONFIG_APXGPT_TIMER_NUM (4)
#endif

#define APXGPT_DEFAULT_BASE   ((uptr)0x10008000)

#define APXGPT_IRQ_EN         (timer_base + 0x0000)
#define APXGPT_IRQ_STA        (timer_base + 0x0004)
#define APXGPT_IRQ_ACK        (timer_base + 0x0008)

#define GPT_REG(off)          (timer_base + 0x10 * CONFIG_APXGPT_TIMER_NUM + (off))
#define GPT_CON               GPT_REG(0x00)
#define GPT_CLK               GPT_REG(0x04)
#define GPT_COUNT             GPT_REG(0x08)
#define GPT_COMPARE           GPT_REG(0x0C)
#define GPT_IRQ_BIT           (1 << (CONFIG_APXGPT_TIMER_NUM - 1))

#define GPT_CLK_SYS           (0)
#define GPT_CLK_RTC           (1)

#define GPT_CLK_DIV1          (0)

#define GPT_EN                (1 << 0)
#define GPT_CLR               (1 << 1)
#define GPT_FREERUN           (3 << 4)

#define GPT_MAX_US_TIMEOUT ((u32)330382100)
#define GPT_MAX_MS_TIMEOUT ((u32)330382)

#define GPT_1US_TICK       ((u32)13)
#define GPT_1MS_TICK       ((u32)13000)

#define TIME_TO_TICK_US(us) ((us)*GPT_1US_TICK + ((us)*0 + (1000-1))/1000)
#define TIME_TO_TICK_MS(ms) ((ms)*GPT_1MS_TICK + ((ms)*520 + (1000-1))/1000)


#ifndef CONFIG_TIMER_BASE
#define CONFIG_TIMER_BASE APXGPT_DEFAULT_BASE
#endif

static volatile uptr timer_base = CONFIG_TIMER_BASE;

static void apxgpt_stop(void) {
    writel_relaxed(0, GPT_CON);
    writel_relaxed(GPT_CLR, GPT_CON);

    clrbits_32(APXGPT_IRQ_EN, GPT_IRQ_BIT);
    writel_relaxed(GPT_IRQ_BIT, APXGPT_IRQ_ACK);
}

static void apxgpt_start(void) {
    writel_relaxed(GPT_CLK_SYS | GPT_CLK_DIV1, GPT_CLK);
    writel_relaxed(GPT_EN | GPT_FREERUN, GPT_CON);
}

void timer_set_base(uptr base) {
    timer_base = base;
}

uptr timer_get_base(void) {
    return timer_base;
}

void timer_init(bool start) {
    apxgpt_stop();

    if (start)
        apxgpt_start();
}

u32 timer_get_tick(void) {
    return readl_relaxed(GPT_COUNT);
}

bool timer_timeout_tick(u32 start_tick, u32 timeout_tick) {
    register u32 cur_tick;
    register u32 elapsed_tick;

    cur_tick = timer_get_tick();

    if (cur_tick >= start_tick)
        elapsed_tick = cur_tick - start_tick;
    else
        elapsed_tick = (0xFFFFFFFF - start_tick) + cur_tick;

    return elapsed_tick >= timeout_tick;
}

u32 timer_tick2time_us(u32 tick) {
    return ((tick + (GPT_1US_TICK - 1)) / GPT_1US_TICK);
}

u32 timer_tick2time_ms(u32 tick) {
    return ((tick + (GPT_1MS_TICK - 1)) / GPT_1MS_TICK);
}

u32 timer_time2tick_us(u32 time_us) {
    if (time_us > GPT_MAX_US_TIMEOUT)
        return GPT_MAX_US_TIMEOUT;

    return TIME_TO_TICK_US(time_us);
}

u32 timer_time2tick_ms(u32 time_ms) {
    if (time_ms > GPT_MAX_MS_TIMEOUT)
        return GPT_MAX_MS_TIMEOUT;

    return TIME_TO_TICK_MS(time_ms);
}

void timer_busy_wait_us(u32 time_us) {
    u32 start_tick = timer_get_tick();
    u32 timeout_tick = timer_time2tick_us(time_us);

    while (!timer_timeout_tick(start_tick, timeout_tick));
}

void timer_busy_wait_ms(u32 time_ms) {
    u32 start_tick = timer_get_tick();
    u32 timeout_tick = timer_time2tick_ms(time_ms);

    while (!timer_timeout_tick(start_tick, timeout_tick));
}

void mdelay(u32 time_ms) {
    timer_busy_wait_ms(time_ms);
}

void udelay(u32 time_us) {
    timer_busy_wait_us(time_us);
}
