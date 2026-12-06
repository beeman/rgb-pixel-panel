// Fake spectrum analyzer: eight bars jump to random targets (the low bars hit
// harder on a steady beat), rise fast, fall slowly, and carry a peak-hold
// pixel that lingers and then drops. Bars run green -> yellow -> orange -> red
// from the bottom up.
#include "../mode.h"
#include <math.h>

namespace spectrum {

static const float RISE = 0.030f; // rows per ms
static const float FALL = 0.0065f;
static const float PEAK_FALL = 0.0050f;
static const uint32_t PEAK_HOLD_MS = 420;
static const uint32_t BEAT_MS = 460;

float height[WIDTH], target[WIDTH], peak[WIDTH];
uint32_t nextTargetAt[WIDTH], peakHoldUntil[WIDTH];
uint32_t last, nextBeat;

// Color by row level from the bottom (0..7).
static const uint8_t LEVEL_RGB[HEIGHT][3] = {{0, 255, 0},   {0, 255, 0},   {40, 255, 0},
                                             {140, 255, 0}, {255, 200, 0}, {255, 110, 0},
                                             {255, 40, 0},  {255, 0, 0}};

void reset(uint32_t now) {
  for (uint8_t i = 0; i < WIDTH; i++) {
    height[i] = target[i] = peak[i] = 0;
    nextTargetAt[i] = now;
    peakHoldUntil[i] = 0;
  }
  last = now;
  nextBeat = now + BEAT_MS;
}

void draw(uint32_t now) {
  uint32_t dt = now - last;
  last = now;
  if (dt > 100) dt = 100;
  const bool beat = (int32_t)(now - nextBeat) >= 0;
  if (beat) nextBeat = now + BEAT_MS;
  for (uint8_t i = 0; i < WIDTH; i++) {
    if (beat && i < 3) {
      target[i] = 5.0f + random(35) / 10.0f;
      nextTargetAt[i] = now + 150;
    } else if ((int32_t)(now - nextTargetAt[i]) >= 0) {
      const float maxv = 7.5f - i * 0.35f;
      target[i] = 0.5f + random((int)(maxv * 10)) / 10.0f;
      if (random(9) == 0) target[i] = 8.0f; // occasional spike
      nextTargetAt[i] = now + 70 + random(200);
    }
    if (height[i] < target[i]) {
      height[i] += RISE * dt;
      if (height[i] > target[i]) height[i] = target[i];
    } else {
      height[i] -= FALL * dt;
      if (height[i] < target[i]) height[i] = target[i];
    }
    if (height[i] > 8) height[i] = 8;
    if (height[i] >= peak[i]) {
      peak[i] = height[i];
      peakHoldUntil[i] = now + PEAK_HOLD_MS;
    } else if ((int32_t)(now - peakHoldUntil[i]) >= 0) {
      peak[i] -= PEAK_FALL * dt;
      if (peak[i] < height[i]) peak[i] = height[i];
    }
  }
  pixels.clear();
  for (uint8_t x = 0; x < WIDTH; x++) {
    const int lvl = lroundf(height[x]);
    for (int l = 0; l < lvl && l < HEIGHT; l++)
      setXY(x, HEIGHT - 1 - l, pixels.Color(LEVEL_RGB[l][0], LEVEL_RGB[l][1], LEVEL_RGB[l][2]));
    int pl = lroundf(peak[x]) - 1;
    if (pl >= lvl && pl < HEIGHT && pl >= 0)
      setXY(x, HEIGHT - 1 - pl, pixels.Color(LEVEL_RGB[pl][0], LEVEL_RGB[pl][1], LEVEL_RGB[pl][2]));
  }
}
} // namespace spectrum

extern const Mode mode_spectrum = {"spectrum",      "Spectrum",     GROUP_EFFECTS, true,
                                   spectrum::reset, spectrum::draw, nullptr,       nullptr};
