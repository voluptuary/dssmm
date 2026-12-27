/* DSSMM carousel motion state shared by SD, Lite and Chis. */
#ifndef DSSMM_BROWSER_MOTION_H
#define DSSMM_BROWSER_MOTION_H

enum { BROWSER_MOTION_UNIT = 256, BROWSER_MOTION_LIMIT = 3 * 256 };

/* Fixed ease-out trajectory from the EZ-FLASH carousel
 * (Launcher_AnimateCarouselMove): five frames from 0 to 256, where 256
 * is the settled end position. The EZ-FLASH lanes standardized on this
 * table instead of a formula, so SuperFW uses the same motion. */
static const unsigned short browser_motion_progress[] = {85, 158, 211, 243, 256};

typedef struct {
  int start;      /* remaining distance when the current move began */
  unsigned frame; /* index into browser_motion_progress */
} browser_motion_state;

typedef struct {
  unsigned due;
  unsigned short held, pending;
} browser_step_input;

/* DE cadence: ten VBlanks before repeating, then five between steps.
   Save a tap during motion so the current five poses are all presented. */
static inline unsigned browser_step_keys(browser_step_input *input, unsigned keys,
                                        unsigned fresh, unsigned now, int moving) {
  if (keys != input->held) {
    input->held = keys;
    input->due = now + 10;
  }
  if (fresh) input->pending = fresh;
  if (moving) return 0;
  if (input->pending) {
    unsigned pending = input->pending;
    input->pending = 0;
    return pending;
  }
  if (!keys || (int)(now - input->due) < 0) return 0;
  input->due = now + 5;
  return keys;
}

static inline int browser_motion_retarget(browser_motion_state *m, int offset, int selection_delta) {
  int next = offset + selection_delta * BROWSER_MOTION_UNIT;
  if (next > BROWSER_MOTION_LIMIT) next = BROWSER_MOTION_LIMIT;
  if (next < -BROWSER_MOTION_LIMIT) next = -BROWSER_MOTION_LIMIT;
  if (next != offset) { m->start = next; m->frame = 0; }
  return next;
}

/* Advances the fixed trajectory; `offset` is the remaining distance. */
static inline int browser_motion_advance(browser_motion_state *m, int offset, unsigned frames) {
  const unsigned last = sizeof(browser_motion_progress) / sizeof(browser_motion_progress[0]);
  if (!frames) return offset;
  if (!offset) { m->start = 0; m->frame = 0; return 0; }
  /* A fresh offset (reset or direct call) restarts the trajectory. */
  if (!m->start || (m->start < 0) != (offset < 0)) { m->start = offset; m->frame = 0; }
  m->frame += frames;
  if (m->frame >= last) { m->start = 0; m->frame = 0; return 0; }
  int abs_start = m->start < 0 ? -m->start : m->start;
  int remaining = (abs_start * (256 - (int)browser_motion_progress[m->frame - 1]) + 255) / 256;
  return m->start < 0 ? -remaining : remaining;
}

#endif
