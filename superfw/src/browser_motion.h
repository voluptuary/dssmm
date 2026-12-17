/* DSSMM carousel motion state shared by SD, Lite and Chis. */
#ifndef DSSMM_BROWSER_MOTION_H
#define DSSMM_BROWSER_MOTION_H

enum { BROWSER_MOTION_UNIT = 256, BROWSER_MOTION_LIMIT = 3 * 256 };

static inline int browser_motion_retarget(int offset, int selection_delta) {
  int next = offset + selection_delta * BROWSER_MOTION_UNIT;
  if (next > BROWSER_MOTION_LIMIT) next = BROWSER_MOTION_LIMIT;
  if (next < -BROWSER_MOTION_LIMIT) next = -BROWSER_MOTION_LIMIT;
  return next;
}

static inline int browser_motion_advance(int offset, unsigned frames) {
  if (!offset || !frames) return offset;
  int abs_offset = offset < 0 ? -offset : offset;
  for (unsigned i = 0; i < frames; ++i) {
    /* Ease-out: step is half the remaining distance, rounded up.
     * This gives a smooth deceleration: 256 -> 128 -> 64 -> 32 -> 16 -> 8 -> 4 -> 2 -> 1 -> 0. */
    int step = (abs_offset + 1) / 2;
    if (step < 1) step = 1;
    if (step >= abs_offset) return 0;
    abs_offset -= step;
  }
  return offset < 0 ? -abs_offset : abs_offset;
}

#endif
