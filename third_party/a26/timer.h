/* SPDX-License-Identifier: GPL-3.0-or-later */
/* RIOT timer helpers, inlined at the decRead/decWrite call sites in
 * memory.c (the INTIM poll loop reads the timer through decRead). */
#ifndef DSSMM_ATARI_TIMER_H
#define DSSMM_ATARI_TIMER_H

#include <stdint.h>
#include "types.h"
#include "extern.h"

extern int timer_res, timer_count, timer_clks;
extern unsigned atari_timer_active, atari_timer_wraps_cleared, atari_timer_irq;

void atari_timer_reset(void);

/* clkadj approximates the access time inside the current instruction.
 * The instruction-level bus does not track per-cycle accesses: at the
 * time of a read/write, memory.c's instruction_clocks still holds the
 * previous instruction's length. An exact timestamp needs a cycle-level
 * bus; see the 2026-12-18 audit note in PROGRESS.md. */
static inline void set_timer(int shift, int count, int clkadj) {
    timer_res = shift;
    timer_count = (count & 255) << shift;
    timer_clks = (uint32_t)a26_cpu_state.clock + (uint32_t)clkadj;
    atari_timer_active = 1;
    atari_timer_wraps_cleared = atari_timer_irq = 0;
}

/* Number of times the 8-bit counter has wrapped since the timer was
 * written. The first underflow is wrap 1; while the interrupt flag is
 * set the counter runs at CPU speed, so later wraps are 256 clocks
 * apart. A latch here lost every wrap after the flag was cleared. */
static inline unsigned timer_wraps(uint32_t elapsed) {
    if (elapsed <= (unsigned)timer_count) return 0;
    return 1u + (elapsed - (unsigned)timer_count - 1u) / 256u;
}

static inline uint32_t timer_elapsed(int clkadj) {
    return (uint32_t)a26_cpu_state.clock + (uint32_t)clkadj - (uint32_t)timer_clks;
}

static inline BYTE timer_value(int clkadj) {
    uint32_t elapsed, divider, seed;
    if (!atari_timer_active) return 0;
    divider = 1u << timer_res;
    seed = (unsigned)timer_count >> timer_res;
    elapsed = timer_elapsed(clkadj);
    /* The legacy instruction-level bus can sample before a pending write. */
    if (elapsed & 0x80000000u) return seed;
    atari_timer_irq = (timer_wraps(elapsed) > atari_timer_wraps_cleared) ? 0x80 : 0;
    if (elapsed <= (unsigned)timer_count)
        return seed - ((elapsed + divider - 1) >> timer_res);
    return 255u - (elapsed - (unsigned)timer_count - 1u);
}

static inline BYTE do_timer(int clkadj) {
    uint32_t elapsed;
    unsigned wraps;
    BYTE result;
    if (!atari_timer_active) return 0;
    elapsed = timer_elapsed(clkadj);
    wraps = timer_wraps(elapsed);
    result = timer_value(clkadj);
    /* A read coinciding with underflow leaves the newly raised flag set;
       otherwise reading INTIM acknowledges every wrap seen so far. */
    if (wraps > atari_timer_wraps_cleared &&
            elapsed != (uint32_t)timer_count + 1u + (wraps - 1u) * 256u) {
        atari_timer_wraps_cleared = wraps;
        atari_timer_irq = 0;
    }
    return result;
}

static inline BYTE do_timer_irq(int clkadj) {
    timer_value(clkadj);
    return atari_timer_irq;
}
#endif
