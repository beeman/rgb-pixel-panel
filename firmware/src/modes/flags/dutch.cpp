// Netherlands: red rows 0-2, white 3-4, blue 5-7 (3+2+3) with the same shimmer.
#include "../mode.h"
#include "shimmer.h"

namespace dutch {
using flags::flagShimmer;

// Netherlands: red 0-2, white 3-4, blue 5-7 (3+2+3).
// An 8-row panel cannot be split into equal thirds (8/3 is not an integer),
// so the white band is one row thinner than red and blue, the usual 8x8 approx.
void drawDutch(uint32_t now) {
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      const uint8_t s = flagShimmer(now, x, y);
      uint32_t c;
      if (y < 3) {
        c = scaleRGB(255, 0, 8, s);
      } else if (y < 5) {
        c = scaleRGB(255, 255, 255, s);
      } else {
        c = scaleRGB(0, 30, 255, s);
      }
      setXY(x, y, c);
    }
  }
}
} // namespace dutch

extern const Mode mode_dutch = {"dutch", "Netherlands",    GROUP_FLAGS, false,
                                nullptr, dutch::drawDutch, nullptr,     nullptr};
