// Lava lamp: four metaballs drift on slow Lissajous paths and blend where they
// meet. The summed field maps to a warm gradient: dim magenta wax background,
// red-orange blobs, amber cores. Blue is only ever in the dim background, so
// nothing reaches white.
#include <math.h>
#include "../mode.h"

namespace lava {

static const uint8_t N = 4;
static const float SPEED = 0.00028f; // radians per ms (very slow)

struct Blob {
  float fx, fy, px, py, r;
};
static const Blob BLOBS[N] = {{0.9f, 1.3f, 0.0f, 1.0f, 1.9f},
                              {1.1f, 0.8f, 2.0f, 4.0f, 1.6f},
                              {0.7f, 1.0f, 4.0f, 2.5f, 2.1f},
                              {1.3f, 0.6f, 5.5f, 0.5f, 1.4f}};

// Gradient stops: wax -> red-orange -> amber.
static const uint8_t A[3] = {55, 0, 40}, B[3] = {255, 20, 0}, C[3] = {255, 150, 0};

uint32_t color(float f) {
  float t = (f - 0.35f) / 1.3f; // 0 at the wax, 1 in a blob core
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  const uint8_t *from = t < 0.5f ? A : B, *to = t < 0.5f ? B : C;
  const float u = t < 0.5f ? t * 2 : (t - 0.5f) * 2;
  return pixels.Color((uint8_t)(from[0] + (to[0] - from[0]) * u),
                      (uint8_t)(from[1] + (to[1] - from[1]) * u),
                      (uint8_t)(from[2] + (to[2] - from[2]) * u));
}

void draw(uint32_t now) {
  const float t = (float)(now % 3000000UL) * SPEED;
  float cx[N], cy[N];
  for (uint8_t i = 0; i < N; i++) {
    cx[i] = 3.5f + 3.2f * sinf(t * BLOBS[i].fx + BLOBS[i].px);
    cy[i] = 3.5f + 3.2f * cosf(t * BLOBS[i].fy + BLOBS[i].py);
  }
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++) {
      float f = 0;
      for (uint8_t i = 0; i < N; i++) {
        const float dx = x - cx[i], dy = y - cy[i];
        f += BLOBS[i].r * BLOBS[i].r / (dx * dx + dy * dy + 0.6f);
      }
      setXY(x, y, color(f));
    }
}
} // namespace lava

extern const Mode mode_lava = {"lava",  "Lava lamp", GROUP_AMBIENT, true,
                               nullptr, lava::draw,  nullptr,       nullptr};
