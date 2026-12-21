/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void memmove32(void *dst, void *src, unsigned count);

int main(void) {
  /* Exact byte semantics for arbitrary lengths, both overlap directions. */
  for (unsigned count = 0; count <= 33; ++count) {
    uint8_t source[64], expected[64], forward[64], backward[64];
    for (unsigned i = 0; i < sizeof(source); ++i)
      source[i] = (uint8_t)(i * 7 + count);
    memcpy(expected, source, sizeof(source));
    memcpy(forward, source, sizeof(source));
    memcpy(backward, source, sizeof(source));

    memmove(expected + 1, expected, count);
    memmove32(forward + 1, forward, count);
    assert(!memcmp(forward, expected, sizeof(forward)));

    memcpy(expected, source, sizeof(source));
    memmove(expected, expected + 1, count);
    memmove32(backward, backward + 1, count);
    assert(!memcmp(backward, expected, sizeof(backward)));
  }
  puts("memmove32: exact byte tails for every length, forward and backward overlap.");
  return 0;
}
