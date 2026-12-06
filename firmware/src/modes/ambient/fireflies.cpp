// Fireflies: nine dim warm lights drift on random walks and pulse on their own
// rhythm. Each light is spread over the four nearest pixels (bilinear), so the
// motion is smooth even on 8x8. Blue is always 0, so it never turns white.
#include <math.h>
#include "../mode.h"

namespace fireflies {

static const uint8_t N = 9;
static const float MAX_SPEED = 0.0016f; // pixels per ms
static const float PEAK = 215;          // brightest channel value of a light

struct Fly {
  float x, y, vx, vy, phase, rate;
};
Fly flies[N];
uint32_t last;

void reset(uint32_t now) {
  for (auto &f : flies) {
    f.x = random(WIDTH * 10) / 10.0f;
    f.y = random(HEIGHT * 10) / 10.0f;
    f.vx = (random(200) - 100) / 100.0f * MAX_SPEED;
    f.vy = (random(200) - 100) / 100.0f * MAX_SPEED;
    f.phase = random(628) / 100.0f;
    f.rate = 0.0018f + random(100) / 100.0f * 0.0020f; // radians per ms
  }
  last = now;
}

void draw(uint32_t now) {
  uint32_t dt = now - last;
  last = now;
  if (dt > 100) dt = 100;
  float acc[HEIGHT][WIDTH] = {};
  for (auto &f : flies) {
    f.vx += (random(200) - 100) / 100.0f * 0.000004f * dt;
    f.vy += (random(200) - 100) / 100.0f * 0.000004f * dt;
    f.vx = fmaxf(-MAX_SPEED, fminf(MAX_SPEED, f.vx));
    f.vy = fmaxf(-MAX_SPEED, fminf(MAX_SPEED, f.vy));
    f.x += f.vx * dt;
    f.y += f.vy * dt;
    if (f.x < -0.4f) {
      f.x = -0.4f;
      f.vx = fabsf(f.vx);
    }
    if (f.x > WIDTH - 0.6f) {
      f.x = WIDTH - 0.6f;
      f.vx = -fabsf(f.vx);
    }
    if (f.y < -0.4f) {
      f.y = -0.4f;
      f.vy = fabsf(f.vy);
    }
    if (f.y > HEIGHT - 0.6f) {
      f.y = HEIGHT - 0.6f;
      f.vy = -fabsf(f.vy);
    }
    f.phase += f.rate * dt;
    float p = 0.5f + 0.5f * sinf(f.phase);
    p = p * p * p; // mostly dark, short glow
    const float b = 0.04f + 0.96f * p;
    const int x0 = (int)floorf(f.x), y0 = (int)floorf(f.y);
    const float wx = f.x - x0, wy = f.y - y0;
    const float w[4] = {(1 - wx) * (1 - wy), wx * (1 - wy), (1 - wx) * wy, wx * wy};
    for (uint8_t k = 0; k < 4; k++) {
      const int x = x0 + (k & 1), y = y0 + (k >> 1);
      if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT) acc[y][x] += w[k] * b;
    }
  }
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++) {
      float v = acc[y][x];
      if (v > 1) v = 1;
      // warm yellow-orange: red full, green ~0.6 of red, no blue
      setXY(x, y, pixels.Color((uint8_t)(PEAK * v), (uint8_t)(PEAK * 0.6f * v), 0));
    }
}
} // namespace fireflies

extern const Mode mode_fireflies = {"fireflies",      "Fireflies",     GROUP_AMBIENT, true,
                                    fireflies::reset, fireflies::draw, nullptr,       nullptr};
