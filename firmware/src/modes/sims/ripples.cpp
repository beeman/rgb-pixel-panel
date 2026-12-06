// Water ripples: random drops land on a dim blue pool and send out expanding,
// fading rings (cyan crest, blue edges) with a weaker inner echo. Overlapping
// rings keep the brighter one instead of adding, so nothing washes to white.
#include <math.h>
#include "../mode.h"

namespace ripples {

static const uint8_t MAX_DROPS = 4;
static const float SPEED = 0.0038f; // pixels per ms
static const float MAX_RADIUS = 6.8f;
static const float WIDTH_PX = 1.05f; // ring half-thickness
static const uint16_t HUE_BLUE = 43690, HUE_CYAN = 32768;
static const uint8_t POOL_VAL = 40;

struct Drop {
  bool on;
  float x, y;
  uint32_t t0;
};
Drop drops[MAX_DROPS];
uint32_t nextDropAt;
uint32_t spawned = 0; // stats for the sim

void reset(uint32_t now) {
  for (auto &d : drops) d.on = false;
  nextDropAt = now + 100;
}

void draw(uint32_t now) {
  if ((int32_t)(now - nextDropAt) >= 0) {
    for (auto &d : drops) {
      if (d.on) continue;
      d.on = true;
      d.x = random(WIDTH * 10) / 10.0f;
      d.y = random(HEIGHT * 10) / 10.0f;
      d.t0 = now;
      spawned++;
      break;
    }
    nextDropAt = now + 450 + random(900);
  }
  float r[MAX_DROPS], fade[MAX_DROPS];
  for (uint8_t i = 0; i < MAX_DROPS; i++) {
    if (!drops[i].on) continue;
    r[i] = (now - drops[i].t0) * SPEED;
    if (r[i] > MAX_RADIUS) {
      drops[i].on = false;
      continue;
    }
    fade[i] = 1.0f - r[i] / MAX_RADIUS;
  }
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      float best = 0;
      for (uint8_t i = 0; i < MAX_DROPS; i++) {
        if (!drops[i].on) continue;
        const float dx = x - drops[i].x, dy = y - drops[i].y;
        const float dist = sqrtf(dx * dx + dy * dy);
        float a = 1.0f - fabsf(dist - r[i]) / WIDTH_PX;                         // crest
        const float e = 0.5f * (1.0f - fabsf(dist - (r[i] - 1.5f)) / WIDTH_PX); // echo
        if (e > a) a = e;
        a *= fade[i];
        if (a > best) best = a;
      }
      if (best > 1) best = 1;
      const uint16_t hue = HUE_BLUE - (uint16_t)((HUE_BLUE - HUE_CYAN) * best);
      const uint8_t val = POOL_VAL + (uint8_t)((255 - POOL_VAL) * best);
      setXY(x, y, pixels.ColorHSV(hue, 255, val));
    }
  }
}
} // namespace ripples

extern const Mode mode_ripples = {"ripples",      "Ripples",     GROUP_SIMS, true,
                                  ripples::reset, ripples::draw, nullptr,    nullptr};
