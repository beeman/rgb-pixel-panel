// Remote mode: draws the last backend frame through setXY(), so the panel
// layout (xy()), brightness, the backend brightness cap and the current
// limiter apply exactly as for local modes. Not demo-eligible.
#include "remote.h"
#include <string.h>
#include "../mode.h"

namespace remotemode {

uint8_t buf[NUM_LEDS * 3]; // starts black

void setFrame(const uint8_t *rgb) {
  memcpy(buf, rgb, sizeof(buf));
}
const uint8_t *frame() {
  return buf;
}

void draw(uint32_t) {
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++) {
      const uint8_t *p = buf + ((uint16_t)y * WIDTH + x) * 3;
      setXY(x, y, pixels.Color(p[0], p[1], p[2]));
    }
}
} // namespace remotemode

extern const Mode mode_remote = {"remote", "Remote",         GROUP_TOOLS, false,
                                 nullptr,  remotemode::draw, nullptr,     nullptr};
