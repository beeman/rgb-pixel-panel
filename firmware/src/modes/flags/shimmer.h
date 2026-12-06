// Shared gentle shimmer used by both flags.
#pragma once
#include <math.h>
#include <stdint.h>

namespace flags {
// Shared gentle shimmer used by both flags.
inline uint8_t flagShimmer(uint32_t now, uint8_t x, uint8_t y) {
  const float w = sinf(now / 450.0f + x * 0.8f + y * 0.35f);
  return (uint8_t)(215 + 40 * w); // 175..255
}
} // namespace flags
