// Falling sand: colored grains drop from a wandering spout, pile up with
// simple gravity (straight down, else diagonally), then the floor opens,
// the pile drains out the bottom, and it starts again.
#include "../mode.h"

namespace sand {

static const uint32_t TICK_MS = 55;
static const uint8_t FULL_GRAINS = 46;    // start draining at this many grains
static const uint32_t FULL_HOLD_MS = 900; // admire the pile before draining
static const uint32_t EMPTY_HOLD_MS = 400;

enum Phase : uint8_t { FILL, HOLD, DRAIN, EMPTY };

bool grain[HEIGHT][WIDTH];
uint16_t hue[HEIGHT][WIDTH];
Phase phase = FILL;
uint32_t lastTick = 0, phaseAt = 0;
uint8_t spoutX = 3;
uint16_t spoutHue = 0;
uint8_t blockedTicks = 0;
uint16_t cycles = 0; // completed fill+drain cycles (stats for the sim)

uint8_t count() {
  uint8_t n = 0;
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++) n += grain[y][x];
  return n;
}

void moveGrain(uint8_t x, uint8_t y, uint8_t nx, uint8_t ny) {
  grain[ny][nx] = true;
  hue[ny][nx] = hue[y][x];
  grain[y][x] = false;
}

void gravity() {
  for (int y = HEIGHT - 2; y >= 0; y--) {
    const bool rtl = random(2); // alternate scan direction: no left/right bias
    for (uint8_t i = 0; i < WIDTH; i++) {
      const uint8_t x = rtl ? WIDTH - 1 - i : i;
      if (!grain[y][x]) continue;
      if (!grain[y + 1][x]) {
        moveGrain(x, y, x, y + 1);
        continue;
      }
      const int first = random(2) ? -1 : 1;
      for (int k = 0; k < 2; k++) {
        const int nx = (int)x + (k == 0 ? first : -first);
        if (nx < 0 || nx >= WIDTH) continue;
        if (!grain[y + 1][nx] && !grain[y][nx]) {
          moveGrain(x, y, nx, y + 1);
          break;
        }
      }
    }
  }
}

void reset(uint32_t now) {
  memset(grain, 0, sizeof(grain));
  phase = FILL;
  phaseAt = now;
  lastTick = now;
  spoutX = 2 + random(4);
  spoutHue = random(65536);
  blockedTicks = 0;
}

void tick(uint32_t now) {
  switch (phase) {
  case FILL:
    if (random(6) == 0) { // spout wanders
      const int nx = (int)spoutX + (random(2) ? 1 : -1);
      if (nx >= 1 && nx <= WIDTH - 2) spoutX = nx;
    }
    if (!grain[0][spoutX]) {
      grain[0][spoutX] = true;
      hue[0][spoutX] = spoutHue;
      spoutHue += 1400; // slow rainbow along the stream
      blockedTicks = 0;
    } else {
      blockedTicks++;
    }
    gravity();
    if (count() >= FULL_GRAINS || blockedTicks > 8) {
      phase = HOLD;
      phaseAt = now;
    }
    break;
  case HOLD:
    gravity();
    if (now - phaseAt >= FULL_HOLD_MS) {
      phase = DRAIN;
      phaseAt = now;
    }
    break;
  case DRAIN:
    for (uint8_t x = 0; x < WIDTH; x++) {
      if (grain[HEIGHT - 1][x] && random(3)) grain[HEIGHT - 1][x] = false; // out the bottom
    }
    gravity();
    if (count() == 0) {
      phase = EMPTY;
      phaseAt = now;
      cycles++;
    }
    break;
  case EMPTY:
    if (now - phaseAt >= EMPTY_HOLD_MS) reset(now);
    break;
  }
}

void draw(uint32_t now) {
  while (now - lastTick >= TICK_MS) {
    lastTick += TICK_MS;
    if (now - lastTick > 500) lastTick = now;
    tick(lastTick);
  }
  pixels.clear();
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++)
      if (grain[y][x]) setXY(x, y, pixels.ColorHSV(hue[y][x], 255, 255));
}
} // namespace sand

extern const Mode mode_sand = {"sand",      "Falling sand", GROUP_SIMS, true,
                               sand::reset, sand::draw,     nullptr,    nullptr};
