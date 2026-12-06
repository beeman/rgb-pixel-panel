// Colombia: yellow rows 0-3, blue 4-5, red 6-7 (2:1:1) with a gentle shimmer.
#include "../mode.h"
#include "shimmer.h"

namespace colombia {
using flags::flagShimmer;

// Colombia: rows 0-3 yellow, 4-5 blue, 6-7 red (2:1:1).
void drawFlag(uint32_t now) {
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      const uint8_t s = flagShimmer(now, x, y);
      uint32_t c;
      if (y < 4) {
        c = scaleRGB(255, 150, 0, s); // yellow (LED yellow needs less green)
      } else if (y < 6) {
        c = scaleRGB(0, 30, 255, s);
      } else {
        c = scaleRGB(255, 0, 8, s);
      }
      setXY(x, y, c);
    }
  }
}
} // namespace colombia

extern const Mode mode_flag = {"flag",  "Colombia",         GROUP_FLAGS, false,
                               nullptr, colombia::drawFlag, nullptr,     nullptr};
