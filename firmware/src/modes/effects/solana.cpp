// Solana: animated diagonal wave purple -> blue -> teal at full saturation.
#include "../mode.h"

namespace solana {
// Brand hues in Adafruit ColorHSV units (0-65535, 0 = red).
// Purple #9945FF ≈ 267°, teal-green #14F195 ≈ 155°. Interpolating hue along
// the short arc (purple → blue → cyan → teal) at sat=255 keeps every pixel
// fully saturated. An RGB lerp of the two brand colors passes through a pale
// grey-blue (all three channels on) that reads as white on WS2812.
static const uint16_t SOLANA_HUE_PURPLE = 48627;
static const uint16_t SOLANA_HUE_TEAL = 28231;

void drawSolana(uint32_t now) {
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      // Triangle wave 0..255, diagonal plus a slow time scroll.
      const uint16_t phase = (uint16_t)((x + y) * 18 + now / 8);
      const uint8_t t = (phase & 0x100) ? (uint8_t)(255 - (phase & 0xFF)) : (uint8_t)(phase & 0xFF);
      // Bias toward the endpoints so purple and teal occupy more of the
      // panel than the blue mid-hue. No gamma32: it would cut the red in
      // purple and make that end read as plain blue.
      uint8_t u;
      if (t < 128) {
        u = (uint16_t)t * t / 128;
      } else {
        const uint8_t d = 255 - t;
        u = 255 - (uint16_t)d * d / 127;
      }
      const uint16_t hue =
          SOLANA_HUE_TEAL + (uint16_t)((uint32_t)(SOLANA_HUE_PURPLE - SOLANA_HUE_TEAL) * u / 255);
      setXY(x, y, pixels.ColorHSV(hue, 255, 255));
    }
  }
}
} // namespace solana

extern const Mode mode_solana = {"solana", "Solana",           GROUP_EFFECTS, true,
                                 nullptr,  solana::drawSolana, nullptr,       nullptr};
