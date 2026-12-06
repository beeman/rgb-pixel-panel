// Heart: a beating red heart (two sizes plus a brightness pulse).
#include "../mode.h"

namespace heart {
// Two 8x8 bitmaps, bit 7 = x 0 (MSB on the left).
static const uint8_t HEART_BIG[8] = {0b01100110, 0b11111111, 0b11111111, 0b11111111,
                                     0b01111110, 0b00111100, 0b00011000, 0b00000000};
static const uint8_t HEART_SM[8] = {0b00000000, 0b00100100, 0b01111110, 0b01111110,
                                    0b00111100, 0b00011000, 0b00000000, 0b00000000};

void drawHeart(uint32_t now) {
  // Lub-dub: two quick large pulses, then a rest, over ~900 ms, plus a
  // brightness pulse so the beats read clearly at low global brightness.
  const uint16_t t = now % 900;
  const bool big = (t < 120) || (t >= 200 && t < 320);
  uint8_t pulse;
  if (big) {
    pulse = 255;
  } else if (t < 200) {
    pulse = 170;
  } else {
    pulse = 130;
  }
  const uint32_t color = scaleRGB(255, 0, 40, pulse);
  const uint8_t *bm = big ? HEART_BIG : HEART_SM;
  pixels.clear();
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      if (bm[y] & (0x80 >> x)) {
        setXY(x, y, color);
      }
    }
  }
}
} // namespace heart

extern const Mode mode_heart = {"heart", "Heart",          GROUP_EFFECTS, true,
                                nullptr, heart::drawHeart, nullptr,       nullptr};
