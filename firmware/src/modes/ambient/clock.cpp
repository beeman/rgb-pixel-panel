// Binary clock, 24 h, Bogota time (TIME_ZONE in config.h, set via NTP).
// Eight columns, BCD from the bottom up, each bit two pixels tall:
//   col 0-1: hours (tens, ones)    red-orange
//   col 2:   gap
//   col 3-4: minutes (tens, ones)  green
//   col 5:   gap
//   col 6-7: seconds (tens, ones)  blue
// Unset bits glow faintly so the grid stays readable (only the bits a digit
// can use: hour tens has 2, minute/second tens 3, ones 4).
// Until the time is known (no NTP yet, or hotspot mode with no internet) it
// shows a "no time yet" pattern: the six digit columns as dim bars with a
// bright dash sweeping across the middle rows.
#include "clock.h"
#include "../mode.h"

namespace clockmode {

static const time_t VALID_AFTER = 1700000000; // 2023-11-14: anything before = not synced
static const uint8_t DIGIT_COLS[6] = {0, 1, 3, 4, 6, 7};
static const uint8_t COL_RGB[3][3] = {{255, 50, 0}, {0, 255, 40}, {0, 70, 255}};
static const uint8_t BITS[6] = {2, 4, 3, 4, 3, 4}; // bits a digit can use (23:59:59)
static const uint8_t OFF_LEVEL = 22;               // unset-bit glow, out of 255

static time_t defaultTime() {
  return time(nullptr);
}
time_t (*timeSource)() = defaultTime;

bool timeValid() {
  return timeSource() > VALID_AFTER;
}

uint32_t unitColor(uint8_t unit, uint8_t level) {
  return scaleRGB(COL_RGB[unit][0], COL_RGB[unit][1], COL_RGB[unit][2], level);
}

void drawNoTime(uint32_t now) {
  pixels.clear();
  const uint8_t sweep = (now / 160) % 6; // which digit column has the dash
  for (uint8_t i = 0; i < 6; i++) {
    const uint8_t x = DIGIT_COLS[i], unit = i / 2;
    for (uint8_t y = 0; y < HEIGHT; y++) setXY(x, y, unitColor(unit, OFF_LEVEL));
    const uint8_t lvl = (i == sweep) ? 255 : 70;
    setXY(x, 3, unitColor(unit, lvl));
    setXY(x, 4, unitColor(unit, lvl));
  }
}

void draw(uint32_t now) {
  const time_t t = timeSource();
  if (t <= VALID_AFTER) {
    drawNoTime(now);
    return;
  }
  struct tm lt;
  localtime_r(&t, &lt);
  const uint8_t digits[6] = {(uint8_t)(lt.tm_hour / 10), (uint8_t)(lt.tm_hour % 10),
                             (uint8_t)(lt.tm_min / 10),  (uint8_t)(lt.tm_min % 10),
                             (uint8_t)(lt.tm_sec / 10),  (uint8_t)(lt.tm_sec % 10)};
  pixels.clear();
  for (uint8_t i = 0; i < 6; i++) {
    const uint8_t x = DIGIT_COLS[i], unit = i / 2;
    for (uint8_t bit = 0; bit < BITS[i]; bit++) {
      const bool on = (digits[i] >> bit) & 1;
      const uint32_t c = unitColor(unit, on ? 255 : OFF_LEVEL);
      const uint8_t y = HEIGHT - 1 - bit * 2; // bit 0 = bottom two pixels
      setXY(x, y, c);
      setXY(x, y - 1, c);
    }
  }
}
} // namespace clockmode

extern const Mode mode_clock = {"clock", "Binary clock",  GROUP_CLOCK, true,
                                nullptr, clockmode::draw, nullptr,     clockmode::timeValid};
