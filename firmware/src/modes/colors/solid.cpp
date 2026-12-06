// Solid: one color fills the panel; several selected colors become horizontal
// stripes (one band per row group). No color selected = white.
#include "../mode.h"

namespace solid {
void drawSolid() {
  if (paletteCount == 0) {
    for (uint8_t y = 0; y < HEIGHT; y++)
      for (uint8_t x = 0; x < WIDTH; x++) setXY(x, y, pixels.Color(255, 255, 255));
    return;
  }
  for (uint8_t y = 0; y < HEIGHT; y++) {
    const uint32_t c = rgb(palette[(uint16_t)y * paletteCount / HEIGHT]);
    for (uint8_t x = 0; x < WIDTH; x++) {
      setXY(x, y, c);
    }
  }
}

void draw(uint32_t) {
  drawSolid();
}
} // namespace solid

extern const Mode mode_solid = {"solid", "Solid",     GROUP_COLORS, false,
                                nullptr, solid::draw, nullptr,      nullptr};
