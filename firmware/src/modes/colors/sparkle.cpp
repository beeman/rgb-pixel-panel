// Sparkle: random LEDs twinkle and fade. Uses the selected colors as its
// palette, or random fully saturated hues if none are selected.
#include "../mode.h"

namespace sparkle {
uint8_t spark[NUM_LEDS][3];
uint32_t lastSparkAt = 0;

void sparkleReset() {
  memset(spark, 0, sizeof(spark));
  lastSparkAt = 0;
}

void drawSparkle(uint32_t now) {
  if (now - lastSparkAt >= 50) {
    lastSparkAt = now;
    for (uint16_t i = 0; i < NUM_LEDS; i++) {
      for (uint8_t c = 0; c < 3; c++) {
        spark[i][c] = ((uint16_t)spark[i][c] * 200) >> 8;
      }
    }
    const uint8_t births = 1 + (random(3) == 0);
    for (uint8_t b = 0; b < births; b++) {
      const uint16_t i = random(NUM_LEDS);
      uint32_t c;
      if (paletteCount == 0) {
        c = pixels.ColorHSV((uint16_t)random(65536), 255, 255);
      } else {
        c = palette[random(paletteCount)];
      }
      spark[i][0] = (c >> 16) & 0xFF;
      spark[i][1] = (c >> 8) & 0xFF;
      spark[i][2] = c & 0xFF;
    }
  }
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    setXY(i % WIDTH, i / WIDTH, pixels.Color(spark[i][0], spark[i][1], spark[i][2]));
  }
}

void reset(uint32_t) {
  sparkleReset();
}
} // namespace sparkle

extern const Mode mode_sparkle = {"sparkle", "Sparkle",      GROUP_COLORS,
                                  true,      sparkle::reset, sparkle::drawSparkle,
                                  nullptr,   nullptr};
