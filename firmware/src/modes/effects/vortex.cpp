// Vortex: a rotating spiral of fully saturated color around the panel center.
// The arms wind and unwind: for half of CYCLE_MS they spiral outward, then they
// ease to a stop and spiral inward, over and over, while the hue slowly drifts.
#include <math.h>
#include "../mode.h"

namespace vortex {

static const float ARMS = 2.0f;
static const float TWIST = 1.15f;        // radians of arm bend per pixel of radius
static const float CYCLE_MS = 12000.0f;  // outward + inward
static const float ROT_PER_MS = 0.0016f; // steady rotation
static const float WIND_RANGE = 5.5f;    // radians the arms wind in/out per half cycle

void draw(uint32_t now) {
  const float t = (float)(now % 600000UL);
  // Smooth back-and-forth radial phase: sin goes -1..1..-1 over a cycle, so
  // arms drift outward on the way up and inward on the way down.
  const float wind = WIND_RANGE * sinf(t * 6.2831853f / CYCLE_MS);
  const float rot = t * ROT_PER_MS;
  const uint16_t drift = (uint16_t)(now * 2);
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      const float dx = x - 3.5f, dy = y - 3.5f;
      const float r = sqrtf(dx * dx + dy * dy);
      const float ang = atan2f(dy, dx);
      const float s = sinf(ARMS * ang + TWIST * r - wind - rot * ARMS);
      const uint8_t v = (uint8_t)(70 + 185 * (0.5f + 0.5f * s));
      const uint16_t hue =
          (uint16_t)((ang + 3.1415927f) * (65535.0f / 6.2831853f)) + (uint16_t)(r * 3500) + drift;
      setXY(x, y, pixels.ColorHSV(hue, 255, v));
    }
  }
}
} // namespace vortex

extern const Mode mode_vortex = {"vortex", "Vortex",     GROUP_EFFECTS, true,
                                 nullptr,  vortex::draw, nullptr,       nullptr};
