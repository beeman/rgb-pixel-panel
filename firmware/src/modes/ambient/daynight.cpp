// Day/night cycle: a sun (day) or crescent moon (night) arcs across the sky
// over a 2-row horizon. Sky color follows Bogota time from NTP: sunrise about
// 06:00, sunset about 18:00, orange at the edges, blue by day, deep blue at
// night with a few twinkling stars. Without time (hotspot, no NTP yet) it runs
// a fast demo day: DEMO_DAY_MS for 24 h, starting just before sunrise.
#include <math.h>
#include <time.h>
#include "clock.h"
#include "../mode.h"

namespace daynight {

static const uint32_t DEMO_DAY_MS = 48000;
static const float SUNRISE = 6.0f, SUNSET = 18.0f;
static const int8_t STARS[6][2] = {{1, 0}, {5, 1}, {3, 2}, {7, 0}, {0, 3}, {6, 3}};

struct Key {
  float h;
  uint8_t r, g, b;
};
static const Key SKY[] = {
    {0, 0, 0, 25},       {5, 0, 0, 40},    {6, 210, 50, 0}, {7.5f, 0, 90, 230}, {12, 0, 120, 255},
    {16.5f, 0, 90, 230}, {18, 220, 40, 0}, {19, 70, 0, 80}, {20, 0, 0, 40},     {24, 0, 0, 25}};
static const uint8_t NKEYS = sizeof(SKY) / sizeof(SKY[0]);

uint32_t startedAt;
bool usedRealTime = false;

void reset(uint32_t now) {
  startedAt = now;
}

float hourNow(uint32_t now) {
  if (clockmode::timeValid()) {
    const time_t t = clockmode::timeSource();
    struct tm lt;
    localtime_r(&t, &lt);
    usedRealTime = true;
    return lt.tm_hour + lt.tm_min / 60.0f + lt.tm_sec / 3600.0f;
  }
  usedRealTime = false;
  const float day = (float)((now - startedAt) % DEMO_DAY_MS) / DEMO_DAY_MS;
  return fmodf(5.0f + day * 24.0f, 24.0f);
}

void skyColor(float h, float &r, float &g, float &b) {
  for (uint8_t i = 0; i + 1 < NKEYS; i++) {
    if (h >= SKY[i].h && h <= SKY[i + 1].h) {
      const float u = (h - SKY[i].h) / (SKY[i + 1].h - SKY[i].h);
      r = SKY[i].r + (SKY[i + 1].r - SKY[i].r) * u;
      g = SKY[i].g + (SKY[i + 1].g - SKY[i].g) * u;
      b = SKY[i].b + (SKY[i + 1].b - SKY[i].b) * u;
      return;
    }
  }
  r = g = 0;
  b = 25;
}

float clamp01(float v) {
  return v < 0 ? 0 : (v > 1 ? 1 : v);
}

// 0 at night .. 1 at midday (for the ground color).
float daylight(float h) {
  if (h < 5.5f || h > 19.5f) return 0;
  if (h < 7.5f) return clamp01((h - 5.5f) / 2.0f);
  if (h > 17.0f) return clamp01((19.5f - h) / 2.5f);
  return 1;
}

float starAlpha(float h) {
  if (h >= 19.5f || h <= 5.0f) return 1;
  if (h > 18.5f) return h - 18.5f;
  if (h < 6.0f) return 6.0f - h;
  return 0;
}

void disc(int x0, int y0, uint32_t c, bool crescent) {
  setXY(x0, y0, c);
  setXY(x0, y0 + 1, c);
  setXY(x0 + 1, y0, c);
  if (!crescent) setXY(x0 + 1, y0 + 1, c);
}

void draw(uint32_t now) {
  const float h = hourNow(now);
  float r, g, b;
  skyColor(h, r, g, b);
  const uint32_t sky = pixels.Color((uint8_t)r, (uint8_t)g, (uint8_t)b);
  for (uint8_t y = 0; y < 6; y++)
    for (uint8_t x = 0; x < WIDTH; x++) setXY(x, y, sky);

  const float sa = starAlpha(h);
  if (sa > 0) {
    for (uint8_t i = 0; i < 6; i++) {
      const float tw = 0.5f + 0.5f * sinf(now * 0.002f + i * 1.7f);
      setXY(STARS[i][0], STARS[i][1],
            scaleRGB(200, 150, 0, (uint8_t)(255 * sa * (0.3f + 0.7f * tw))));
    }
  }

  // Sun between sunrise and sunset, moon the rest of the time. p = 0..1 along the arc.
  const bool day = h >= SUNRISE && h < SUNSET;
  const float p =
      day ? (h - SUNRISE) / (SUNSET - SUNRISE)
          : (h >= SUNSET ? (h - SUNSET) : (h + 24.0f - SUNSET)) / (24.0f - (SUNSET - SUNRISE));
  const int x0 = (int)lroundf(-1 + p * 8.0f);
  const int y0 = (int)lroundf(5.0f - sinf(p * 3.1415927f) * 5.0f);
  if (day)
    disc(x0, y0, pixels.Color(255, 190, 0), false);
  else
    disc(x0, y0, pixels.Color(160, 170, 255), true);

  // 2-row horizon (drawn last so the sun and moon rise out of it).
  const float k = 0.18f + 0.82f * daylight(h);
  const uint32_t g1 = scaleRGB(0, 120, 20, (uint8_t)(255 * k));
  const uint32_t g2 = scaleRGB(0, 120, 20, (uint8_t)(255 * k * 0.6f));
  for (uint8_t x = 0; x < WIDTH; x++) {
    setXY(x, 6, g1);
    setXY(x, 7, g2);
  }
}
} // namespace daynight

extern const Mode mode_daynight = {"daynight",      "Day / night",  GROUP_AMBIENT, true,
                                   daynight::reset, daynight::draw, nullptr,       nullptr};
