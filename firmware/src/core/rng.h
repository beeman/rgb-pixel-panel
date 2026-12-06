// The one random-number generator every mode uses.
//
// Why not Arduino's random(): on the ESP32 it is the hardware RNG (not
// seedable) until randomSeed() is called, and then newlib's rand(), whose
// state is per FreeRTOS task. Show mode (src/show) needs every take to render
// frame-identically, on the board AND in the off-device sim, so this is a
// small generator that is bit-for-bit glibc's rand() (TYPE_3, r[i] = r[i-3] +
// r[i-31]) and is seeded explicitly. Same seed -> same stream everywhere.
//
// Including mode.h (or this header) turns every random(...) call in a mode
// into rng::random_(...), so modes did not have to change.
#pragma once
#include <Arduino.h> // first: it declares random(), which the macro below must not rewrite
#include <stdint.h>

namespace rng {
void seed(uint32_t s);  // 0 is treated as 1 (like glibc)
int32_t rand31();       // 0 .. 2^31-1, same stream as glibc rand() after srand(s)
void seedFromEntropy(); // normal (non-show) operation: hardware randomness
inline long random_(long n) {
  return n > 0 ? (long)(rand31() % n) : 0;
}
inline long random_(long a, long b) {
  return b > a ? a + (long)(rand31() % (b - a)) : a;
}
} // namespace rng

#ifdef random
#undef random
#endif
#define random(...) rng::random_(__VA_ARGS__)
