// Kaleidoscope: a 4x4 patch of evolving colored pixels in the top-left
// corner, mirrored into all four quadrants. New pixels appear with a hue that
// drifts around the wheel and then fade, so the pattern keeps morphing.
#include "../mode.h"

namespace kaleido {

static const uint32_t TICK_MS = 85;
static const uint8_t FADE = 14; // value lost per tick
static const uint8_t HALF = 4;

uint16_t hue[HALF][HALF];
uint8_t val[HALF][HALF];
uint16_t baseHue;
int8_t wx, wy; // a wandering "painter" so the patterns move, not just blink
uint32_t last;

void reset(uint32_t now) {
  memset(val, 0, sizeof(val));
  memset(hue, 0, sizeof(hue));
  baseHue = random(65536);
  wx = random(HALF);
  wy = random(HALF);
  last = now;
}

void tick() {
  for (uint8_t y = 0; y < HALF; y++)
    for (uint8_t x = 0; x < HALF; x++) val[y][x] = val[y][x] > FADE ? val[y][x] - FADE : 0;
  // (not constrain(): that macro evaluates its argument several times)
  int nx = wx + (int)random(3) - 1, ny = wy + (int)random(3) - 1;
  wx = nx < 0 ? 0 : (nx > HALF - 1 ? HALF - 1 : nx);
  wy = ny < 0 ? 0 : (ny > HALF - 1 ? HALF - 1 : ny);
  hue[wy][wx] = baseHue;
  val[wy][wx] = 255;
  if (random(3) == 0) { // plus a random sparkle
    const uint8_t x = random(HALF), y = random(HALF);
    hue[y][x] = baseHue + 20000;
    val[y][x] = 255;
  }
  baseHue += 1100;
}

void draw(uint32_t now) {
  while (now - last >= TICK_MS) {
    last += TICK_MS;
    if (now - last > 500) last = now;
    tick();
  }
  for (uint8_t y = 0; y < HALF; y++)
    for (uint8_t x = 0; x < HALF; x++) {
      const uint32_t c = val[y][x] ? pixels.ColorHSV(hue[y][x], 255, val[y][x]) : 0;
      setXY(x, y, c);
      setXY(WIDTH - 1 - x, y, c);
      setXY(x, HEIGHT - 1 - y, c);
      setXY(WIDTH - 1 - x, HEIGHT - 1 - y, c);
    }
}
} // namespace kaleido

extern const Mode mode_kaleido = {"kaleido",      "Kaleidoscope", GROUP_EFFECTS, true,
                                  kaleido::reset, kaleido::draw,  nullptr,       nullptr};
