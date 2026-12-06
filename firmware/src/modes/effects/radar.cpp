// Radar sweep: a green beam rotates around the panel center, leaving a
// fading trail. Five amber blips sit at random cells and flash when the beam
// sweeps over them, then fade; some relocate once they have faded.
#include <math.h>
#include "../mode.h"

namespace radar {

static const float PERIOD_MS = 3200.0f;
static const float TRAIL_RAD = 2.0f;
static const uint32_t BLIP_FADE_MS = 1800;
static const uint8_t NBLIPS = 5;
static const float CX = 3.5f, CY = 3.5f;

struct Blip {
  uint8_t x, y;
  float ang, lastDiff;
  uint32_t sweptAt;
  bool lit, relocate;
};
Blip blips[NBLIPS];
uint32_t sweeps = 0; // stats for the sim

float pixelAngle(float x, float y) {
  return atan2f(y - CY, x - CX);
}

float beamAngle(uint32_t now) {
  return fmodf((float)(now % (uint32_t)PERIOD_MS) / PERIOD_MS * 6.2831853f, 6.2831853f) -
         3.1415927f;
}

float diffBehind(float beam, float pix) { // radians the beam has moved past `pix`, 0..2pi
  float d = beam - pix;
  while (d < 0) d += 6.2831853f;
  while (d >= 6.2831853f) d -= 6.2831853f;
  return d;
}

void place(Blip &b, uint32_t now) {
  for (uint8_t tries = 0; tries < 20; tries++) {
    b.x = random(WIDTH);
    b.y = random(HEIGHT);
    const float dx = b.x - CX, dy = b.y - CY;
    if (dx * dx + dy * dy >= 2.5f * 2.5f - 3.0f) break; // keep off the very center
  }
  b.ang = pixelAngle(b.x, b.y);
  b.lastDiff = diffBehind(beamAngle(now), b.ang);
  b.lit = false;
  b.relocate = false;
}

void reset(uint32_t now) {
  for (auto &b : blips) place(b, now);
}

void draw(uint32_t now) {
  const float beam = beamAngle(now);
  for (auto &b : blips) {
    const float d = diffBehind(beam, b.ang);
    if (d < b.lastDiff) { // the beam just wrapped past this blip
      b.lit = true;
      b.sweptAt = now;
      b.relocate = random(3) == 0;
      sweeps++;
    }
    b.lastDiff = d;
    if (b.lit && now - b.sweptAt >= BLIP_FADE_MS) {
      b.lit = false;
      if (b.relocate) place(b, now);
    }
  }
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      const float d = diffBehind(beam, pixelAngle(x, y));
      float a = d < TRAIL_RAD ? 1.0f - d / TRAIL_RAD : 0.0f;
      a = a * a;
      const uint8_t g = (uint8_t)(255 * a);
      setXY(x, y, pixels.Color(0, g > 6 ? g : 6, 0)); // faint green floor so the grid reads
    }
  }
  for (auto &b : blips) {
    if (!b.lit) continue;
    const float f = 1.0f - (float)(now - b.sweptAt) / BLIP_FADE_MS;
    setXY(b.x, b.y, scaleRGB(255, 120, 0, (uint8_t)(255 * f)));
  }
}
} // namespace radar

extern const Mode mode_radar = {"radar",      "Radar",     GROUP_EFFECTS, true,
                                radar::reset, radar::draw, nullptr,       nullptr};
