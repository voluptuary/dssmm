/* SPDX-License-Identifier: GPL-3.0-or-later */
/* RIOT countdown state: first decrement after one clock, then the
 * selected divider; after underflow the counter runs at CPU clock
 * speed. No host wall clock. The accessors live in timer.h (inlined
 * at the decRead/decWrite call sites). */
#include <stdint.h>
#include "types.h"
#include "vmachine.h"
#include "timer.h"
#include "extern.h"

unsigned atari_timer_active, atari_timer_wraps_cleared, atari_timer_irq;

void atari_timer_reset(void) {
    atari_timer_active = atari_timer_wraps_cleared = atari_timer_irq = 0;
    timer_res = 10;
    timer_count = timer_clks = 0;
}
