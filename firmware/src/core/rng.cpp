#include "rng.h"
#ifdef ARDUINO_ARCH_ESP32
#include <esp_random.h>
#endif

namespace rng {
static int32_t r[34];
static uint8_t fi = 3, ri = 0; // front / rear indexes into the 31-word ring

static void init(uint32_t s) {
  if (s == 0) s = 1;
  int32_t word = (int32_t)s;
  r[0] = word;
  for (int i = 1; i < 31; i++) {
    const int32_t hi = word / 127773, lo = word % 127773;
    word = 16807 * lo - 2836 * hi;
    if (word < 0) word += 2147483647;
    r[i] = word;
  }
  fi = 3;
  ri = 0;
}

static uint32_t step() {
  r[fi] = (int32_t)((uint32_t)r[fi] + (uint32_t)r[ri]);
  const uint32_t out = ((uint32_t)r[fi]) >> 1;
  if (++fi >= 31) fi = 0;
  if (++ri >= 31) ri = 0;
  return out;
}

void seed(uint32_t s) {
  init(s);
  for (int i = 0; i < 310; i++) step();
}

int32_t rand31() {
  return (int32_t)step();
}

void seedFromEntropy() {
#ifdef ARDUINO_ARCH_ESP32
  seed(esp_random());
#else
  static uint32_t n = 12345; // sim: fixed, the sim never needs entropy
  seed(n += 7919);
#endif
}
} // namespace rng
