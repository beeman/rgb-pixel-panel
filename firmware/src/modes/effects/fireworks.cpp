// Fireworks: a rocket climbs from the bottom with a dim trail, bursts into
// radial sparks of one saturated hue, and the sparks fall and fade.
// Pixels are written with "brightest wins" instead of adding colors, so
// overlapping bursts never mix into white.
#include <math.h>
#include "../mode.h"

namespace fireworks {

static const uint32_t TICK_MS = 30;
static const uint8_t MAX_ROCKETS = 2;
static const uint8_t MAX_SPARKS = 40;
static const uint8_t FADE = 205;         // trail persistence per tick (/256)
static const float GRAVITY = 0.012f;     // px per tick^2
static const float ROCKET_SPEED = 0.28f; // px per tick

struct Rocket {
  bool on;
  float x, y, targetY;
  uint16_t hue;
};
struct Spark {
  bool on;
  float x, y, vx, vy;
  uint8_t life;  // brightness 0..255
  uint8_t decay; // per tick
  uint16_t hue;
};

uint8_t fb[HEIGHT][WIDTH][3];
Rocket rockets[MAX_ROCKETS];
Spark sparks[MAX_SPARKS];
uint32_t lastTick = 0;
uint32_t nextLaunchAt = 0;
uint32_t bursts = 0; // stats for the sim

// Write (r,g,b) only if it is brighter than what is already there.
void plot(int x, int y, uint32_t c) {
  if (x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT) return;
  const uint8_t r = c >> 16, g = c >> 8, b = c;
  uint8_t *p = fb[y][x];
  const uint8_t newMax = r > g ? (r > b ? r : b) : (g > b ? g : b);
  const uint8_t oldMax = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]);
  if (newMax >= oldMax) {
    p[0] = r;
    p[1] = g;
    p[2] = b;
  }
}

uint32_t hsv(uint16_t hue, uint8_t val) {
  // Plain HSV (no white mixing): Adafruit's ColorHSV returns 0x00RRGGBB.
  return Adafruit_NeoPixel::ColorHSV(hue, 255, val);
}

void launch(uint32_t now) {
  for (auto &r : rockets) {
    if (r.on) continue;
    r.on = true;
    r.x = 1 + random(WIDTH - 2);
    r.y = HEIGHT - 1;
    r.targetY = 1 + random(3); // burst in rows 1-3
    r.hue = random(65536);
    break;
  }
  nextLaunchAt = now + 500 + random(900);
}

void burst(const Rocket &r) {
  bursts++;
  const uint8_t n = 10 + random(5);
  const float a0 = random(628) / 100.0f;
  uint8_t made = 0;
  for (auto &s : sparks) {
    if (made >= n) break;
    if (s.on) continue;
    const float a = a0 + made * (6.2832f / n);
    const float sp = 0.16f + random(100) / 450.0f; // 0.16..0.38 px/tick
    s.on = true;
    s.x = r.x;
    s.y = r.y;
    s.vx = cosf(a) * sp;
    s.vy = sinf(a) * sp - 0.05f;
    s.life = 255;
    s.decay = 7 + random(6);
    s.hue = r.hue + (int16_t)(random(4000) - 2000); // slight hue spread
    made++;
  }
  plot(lroundf(r.x), lroundf(r.y), hsv(r.hue, 255));
}

void reset(uint32_t now) {
  memset(fb, 0, sizeof(fb));
  for (auto &r : rockets) r.on = false;
  for (auto &s : sparks) s.on = false;
  lastTick = now;
  nextLaunchAt = now + 200;
}

void tick(uint32_t now) {
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++)
      for (uint8_t c = 0; c < 3; c++) fb[y][x][c] = ((uint16_t)fb[y][x][c] * FADE) >> 8;

  if ((int32_t)(now - nextLaunchAt) >= 0) launch(now);

  for (auto &r : rockets) {
    if (!r.on) continue;
    r.y -= ROCKET_SPEED;
    if (r.y <= r.targetY) {
      r.on = false;
      burst(r);
    } else {
      // Warm rocket head (orange), trail fades out via the framebuffer.
      plot(lroundf(r.x), lroundf(r.y), Adafruit_NeoPixel::Color(255, 110, 0));
    }
  }
  for (auto &s : sparks) {
    if (!s.on) continue;
    s.x += s.vx;
    s.y += s.vy;
    s.vy += GRAVITY;
    s.vx *= 0.97f;
    if (s.life <= s.decay || s.x < -1 || s.x > WIDTH || s.y > HEIGHT) {
      s.on = false;
      continue;
    }
    s.life -= s.decay;
    plot(lroundf(s.x), lroundf(s.y), hsv(s.hue, s.life));
  }
}

void draw(uint32_t now) {
  while (now - lastTick >= TICK_MS) {
    lastTick += TICK_MS;
    if (now - lastTick > 500) lastTick = now; // after a long stall, don't replay it all
    tick(lastTick);
  }
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++)
      setXY(x, y, pixels.Color(fb[y][x][0], fb[y][x][1], fb[y][x][2]));
}
} // namespace fireworks

extern const Mode mode_fireworks = {"fireworks",      "Fireworks",     GROUP_EFFECTS, true,
                                    fireworks::reset, fireworks::draw, nullptr,       nullptr};
