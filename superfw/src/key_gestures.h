/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef KEY_GESTURES_H
#define KEY_GESTURES_H

#include <stdbool.h>

/* DE gestures: a long START hold deletes, a short tap opens Start, and a
   double SELECT tap toggles favourite. The state machine is pure so the
   timing is host-tested; frames are menu frames. */
#define KEY_GESTURE_HOLD_FRAMES   120
#define KEY_GESTURE_DOUBLE_FRAMES 20

#define KEY_GESTURE_START         0x01
#define KEY_GESTURE_START_LONG    0x02
#define KEY_GESTURE_SELECT_DOUBLE 0x04

typedef struct {
  unsigned start_frames, select_frames;
  bool start_pending, start_consumed, select_pending;
} key_gesture_state;

static inline unsigned key_gesture_step(key_gesture_state *state,
                                        bool start_held, bool start_pressed,
                                        bool select_pressed, bool list_context) {
  unsigned events = 0;
  if (select_pressed) {
    if (state->select_pending) {
      events |= KEY_GESTURE_SELECT_DOUBLE;
      state->select_pending = false;
    } else {
      state->select_pending = true;
      state->select_frames = 0;
    }
  } else if (state->select_pending &&
             ++state->select_frames > KEY_GESTURE_DOUBLE_FRAMES) {
    state->select_pending = false;
  }
  if (start_pressed) {
    if (list_context) {
      state->start_pending = true;
      state->start_frames = 0;
      state->start_consumed = false;
    } else {
      events |= KEY_GESTURE_START;
    }
  }
  if (state->start_pending) {
    if (start_held) {
      if (state->start_frames < KEY_GESTURE_HOLD_FRAMES &&
          ++state->start_frames == KEY_GESTURE_HOLD_FRAMES) {
        events |= KEY_GESTURE_START_LONG;
        state->start_consumed = true;
      }
    } else {
      if (!state->start_consumed) events |= KEY_GESTURE_START;
      state->start_pending = false;
    }
  }
  return events;
}

#endif
