// Rainbow: diagonal color wash (the default at first boot).
#include "../mode.h"

namespace rainbow {

void drawRainbow(uint32_t now) {
  const uint16_t base = (uint16_t)(now * 20);
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      const uint16_t hue = base + (uint16_t)((x + y) * (65536UL / 16));
      setXY(x, y, pixels.gamma32(pixels.ColorHSV(hue)));
    }
  }
}
} // namespace rainbow

extern const Mode mode_rainbow = {
    "rainbow", "Rainbow", GROUP_COLORS, true, nullptr, rainbow::drawRainbow, nullptr, nullptr};
