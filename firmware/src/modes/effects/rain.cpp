// Matrix rain: green falling trails with fading tails (ignores color selection).
#include "../mode.h"

namespace rain {
uint8_t trail[WIDTH][HEIGHT]; // [x][y] intensity
int8_t rainHead[WIDTH];       // head row; negative = waiting to enter
uint16_t rainInterval[WIDTH]; // ms per step for each column
uint32_t rainLastStep[WIDTH];

void rainReset(uint32_t now) {
  memset(trail, 0, sizeof(trail));
  for (uint8_t x = 0; x < WIDTH; x++) {
    rainHead[x] = -(int8_t)random(0, 8);
    rainInterval[x] = random(70, 200);
    rainLastStep[x] = now;
  }
}

void drawRain(uint32_t now) {
  for (uint8_t x = 0; x < WIDTH; x++) {
    if (now - rainLastStep[x] >= rainInterval[x]) {
      rainLastStep[x] = now;
      for (uint8_t y = 0; y < HEIGHT; y++) {
        trail[x][y] = ((uint16_t)trail[x][y] * 160) >> 8; // fade tail
      }
      rainHead[x]++;
      if (rainHead[x] >= 0 && rainHead[x] < HEIGHT) {
        trail[x][rainHead[x]] = 255; // bright head
      }
      if (rainHead[x] >= HEIGHT + 7) { // tail has left; wait, then restart
        rainHead[x] = -(int8_t)random(1, 8);
        rainInterval[x] = random(70, 200);
      }
    }
  }
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      const uint8_t v = trail[x][y];
      const uint8_t w = (v >= 250) ? 70 : 0; // head is whitish green
      setXY(x, y, pixels.Color(w, v, w));
    }
  }
}
} // namespace rain

extern const Mode mode_rain = {"rain",          "Matrix rain",  GROUP_EFFECTS, true,
                               rain::rainReset, rain::drawRain, nullptr,       nullptr};
