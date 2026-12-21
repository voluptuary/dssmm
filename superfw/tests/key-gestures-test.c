/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>

#include "key_gestures.h"

int main(void) {
  key_gesture_state state = {0};
  /* A short START in a list defers the Start event to release. */
  assert(key_gesture_step(&state, true, true, false, true) == 0);
  for (int i = 1; i < 10; ++i)
    assert(key_gesture_step(&state, true, false, false, true) == 0);
  assert(key_gesture_step(&state, false, false, false, true) == KEY_GESTURE_START);
  assert(key_gesture_step(&state, false, false, false, true) == 0);

  /* A long hold emits the delete gesture exactly once and no Start on release. */
  assert(key_gesture_step(&state, true, true, false, true) == 0);
  unsigned events = 0;
  for (int i = 1; i <= KEY_GESTURE_HOLD_FRAMES; ++i)
    events |= key_gesture_step(&state, true, false, false, true);
  assert(events == KEY_GESTURE_START_LONG);
  for (int i = 0; i < 5; ++i)
    assert(key_gesture_step(&state, true, false, false, true) == 0);
  assert(key_gesture_step(&state, false, false, false, true) == 0);

  /* Outside a list the Start event is immediate and holds are not delete. */
  assert(key_gesture_step(&state, true, true, false, false) == KEY_GESTURE_START);
  for (int i = 0; i < KEY_GESTURE_HOLD_FRAMES + 2; ++i)
    assert(key_gesture_step(&state, true, false, false, false) == 0);
  assert(key_gesture_step(&state, false, false, false, false) == 0);

  /* Double SELECT within the window, singles and late presses are not it. */
  assert(key_gesture_step(&state, false, false, true, true) == 0);
  for (int i = 0; i < 5; ++i)
    assert(key_gesture_step(&state, false, false, false, true) == 0);
  assert(key_gesture_step(&state, false, false, true, true) == KEY_GESTURE_SELECT_DOUBLE);
  assert(key_gesture_step(&state, false, false, false, true) == 0);
  assert(key_gesture_step(&state, false, false, true, true) == 0);
  for (int i = 0; i <= KEY_GESTURE_DOUBLE_FRAMES; ++i)
    assert(key_gesture_step(&state, false, false, false, true) == 0);
  assert(key_gesture_step(&state, false, false, true, true) == 0);
  for (int i = 0; i < 5; ++i)
    assert(key_gesture_step(&state, false, false, false, true) == 0);
  assert(key_gesture_step(&state, false, false, true, true) == KEY_GESTURE_SELECT_DOUBLE);

  /* A fresh double tap needs two more presses. */
  assert(key_gesture_step(&state, false, false, true, true) == 0);
  assert(key_gesture_step(&state, false, false, false, true) == 0);
  assert(key_gesture_step(&state, false, false, true, true) == KEY_GESTURE_SELECT_DOUBLE);
  puts("Key gestures: deferred Start, long-hold delete latch, immediate non-list Start and double SELECT passed.");
  return 0;
}
