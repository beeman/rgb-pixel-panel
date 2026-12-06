// Fire: classic heat-map fire rising from the bottom row. Palette stays in
// deep red, orange and yellow; blue is always 0, so it can never wash to white.
#include "../mode.h"

namespace fire {
uint8_t fireHeat[HEIGHT][WIDTH]; // [y][x], 0-255
uint32_t fireLastAt = 0;

void fireReset() {
  memset(fireHeat, 0, sizeof(fireHeat));
  for (uint8_t x = 0; x < WIDTH; x++) {
    // Start in the red-orange band, not the old 160-255 (yellow-white) range.
    fireHeat[HEIGHT - 1][x] = 110 + (uint8_t)random(50);
  }
  fireLastAt = 0;
}

// Heat ramp in display space: black -> deep red -> orange -> yellow.
// Blue stays 0, so nothing can wash out to white. gamma32 is not used
// here: it crushed mid-row orange (G≈80) down to almost 0, leaving a
// flat red wall instead of a rising flame.
uint32_t heatColor(uint8_t h) {
  uint8_t r, g, b = 0;
  if (h < 80) {
    r = (uint16_t)h * 255 / 80; // dim ember to full red
    g = 0;
  } else if (h < 130) {
    r = 255;
    g = (uint16_t)(h - 80) * 90 / 50; // red to orange (255, 90, 0)
  } else if (h < 180) {
    r = 255;
    g = 90 + (uint16_t)(h - 130) * 90 / 50; // orange to yellow-orange
  } else {
    r = 255;
    g = 180 + (uint16_t)(h - 180) * 50 / 75; // rich yellow tip, no blue
  }
  return pixels.Color(r, g, b);
}

void drawFire(uint32_t now) {
  if (now - fireLastAt >= 40) {
    fireLastAt = now;
    // Rise and cool: each cell takes heat from the row(s) below, then loses
    // a random amount so the flame tapers and flickers as it climbs. Cooling
    // is stronger than before; on an 8-row panel the old 0-13 drop left the
    // top still yellow-white.
    for (uint8_t y = 0; y < HEIGHT - 1; y++) {
      for (uint8_t x = 0; x < WIDTH; x++) {
        uint16_t sum = 0;
        uint8_t n = 0;
        for (int dx = -1; dx <= 1; dx++) {
          const int sx = (int)x + dx;
          if (sx < 0 || sx >= WIDTH) {
            continue;
          }
          sum += fireHeat[y + 1][sx];
          n++;
        }
        if (y + 2 < HEIGHT) {
          sum += fireHeat[y + 2][x];
          n++;
        }
        // Cool more toward the top so the flame tapers instead of filling
        // the panel with a flat band of heat.
        const int cool = 8 + (int)(HEIGHT - 1 - y) * 2 + (int)random(0, 16);
        const int v = (int)(sum / n) - cool;
        fireHeat[y][x] = v < 0 ? 0 : (uint8_t)v;
      }
    }
    // Bottom row: mostly red-orange embers, occasional hotter spark.
    for (uint8_t x = 0; x < WIDTH; x++) {
      int v = (int)fireHeat[HEIGHT - 1][x] + (int)random(0, 36) - 16;
      if (random(6) == 0) {
        v = 150 + (int)random(70); // 150-219, orange to yellow tip
      }
      if (v < 70) {
        v = 70 + (int)random(40); // keep a living ember bed
      }
      if (v > 230) {
        v = 230; // cap below a full-white heat value
      }
      fireHeat[HEIGHT - 1][x] = (uint8_t)v;
    }
  }
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      setXY(x, y, heatColor(fireHeat[y][x]));
    }
  }
}

void reset(uint32_t) {
  fireReset();
}
} // namespace fire

extern const Mode mode_fire = {"fire",      "Fire",         GROUP_EFFECTS, true,
                               fire::reset, fire::drawFire, nullptr,       nullptr};
