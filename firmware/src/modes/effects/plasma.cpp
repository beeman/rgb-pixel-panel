// Plasma: smooth, shifting sine-wave color field. Every pixel is a fully
// saturated hue (at most two LED channels lit), so it never washes to white.
#include <math.h>
#include "../mode.h"

namespace plasma {

static const float SPEED = 0.0011f; // radians per ms of the base wave

void draw(uint32_t now) {
  const float t = now * SPEED;
  const float cx = 3.5f + 2.5f * sinf(t * 0.7f); // wandering center
  const float cy = 3.5f + 2.5f * cosf(t * 0.53f);
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      const float dx = x - cx, dy = y - cy;
      float v = sinf(x * 0.55f + t) + sinf(y * 0.47f - t * 0.8f) +
                sinf((x + y) * 0.35f + t * 0.6f) + sinf(sqrtf(dx * dx + dy * dy) * 0.9f - t * 1.3f);
      // v in [-4, 4] -> one full hue turn, plus a slow global hue drift.
      const uint16_t hue = (uint16_t)((v + 4.0f) * (65535.0f / 8.0f)) + (uint16_t)(now * 3);
      setXY(x, y, pixels.ColorHSV(hue, 255, 255));
    }
  }
}
} // namespace plasma

extern const Mode mode_plasma = {"plasma", "Plasma",     GROUP_EFFECTS, true,
                                 nullptr,  plasma::draw, nullptr,       nullptr};
