// Off: all LEDs dark.
#include "../mode.h"

namespace off {
void draw(uint32_t) {
  pixels.clear();
}
} // namespace off

extern const Mode mode_off = {"off",   "Off",     GROUP_COLORS, false,
                              nullptr, off::draw, nullptr,      nullptr};
