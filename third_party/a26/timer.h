/* SPDX-License-Identifier: GPL-3.0-or-later */
/* RIOT timer helpers, inlined at the decRead/decWrite call sites in
 * memory.c (the INTIM poll loop reads the timer through decRead). */
#ifndef DSSMM_ATARI_TIMER_H
#define DSSMM_ATARI_TIMER_H

#include <stdint.h>
#include "types.h"
#include "extern.h"

extern int timer_res, timer_count, timer_clks;
extern unsigned atari_timer_active, atari_timer_overflowed, atari_timer_irq;

void atari_timer_reset(void);

static inline void set_timer(int shift, int count, int clkadj) {
    timer_res = shift;
    timer_count = (count & 255) << shift;
    timer_clks = (uint32_t)a26_cpu_state.clock + (uint32_t)clkadj;
    atari_timer_active = 1;
    atari_timer_overflowed = atari_timer_irq = 0;
}

static inline BYTE timer_value(int clkadj) {
    uint32_t elapsed, divider, seed;
    if (!atari_timer_active) return 0;
    divider = 1u << timer_res;
    seed = (unsigned)timer_count >> timer_res;
    elapsed = (uint32_t)a26_cpu_state.clock + (uint32_t)clkadj - (uint32_t)timer_clks;
    /* The legacy instruction-level bus can sample before a pending write. */
    if (elapsed & 0x80000000u) return seed;
    if (elapsed <= (unsigned)timer_count)
        return seed - ((elapsed + divider - 1) >> timer_res);
    if (!atari_timer_overflowed) {
        atari_timer_overflowed = 1;
        atari_timer_irq = 0x80;
    }
    return 255u - (elapsed - (unsigned)timer_count - 1u);
}

static inline BYTE do_timer(int clkadj) {
    BYTE result = timer_value(clkadj);
    /* A read coinciding with underflow leaves the newly raised flag set. */
    if ((uint32_t)a26_cpu_state.clock + (uint32_t)clkadj - (uint32_t)timer_clks !=
            (uint32_t)timer_count + 1u)
        atari_timer_irq = 0;
    return result;
}

static inline BYTE do_timer_irq(int clkadj) {
    timer_value(clkadj);
    return atari_timer_irq;
}
#endif
