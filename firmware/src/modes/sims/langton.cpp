// Langton's ant on a wrapping 8x8 torus. The ant turns right on an empty
// cell and left on a lit one, flipping it and stepping forward. Lit cells keep
// a trail color (hue drifts from yellow through green and cyan to blue as the
// run goes on); the ant itself blinks red. A new run starts after MAX_STEPS,
// or as soon as the whole state (cells + ant) repeats, which on an 8x8 torus
// is what a "highway" turns into. Cycle detection is Brent's algorithm.
#include "../mode.h"

namespace langton {

static const uint32_t STEP_MS = 35;
static const uint32_t HOLD_MS = 900; // show the final picture before restarting
static const uint16_t MAX_STEPS = 700;
static const uint16_t HUE_START = 9000, HUE_SPAN = 32000, HUE_STEP = 450;

static const int8_t DX[4] = {0, 1, 0, -1}; // up, right, down, left
static const int8_t DY[4] = {-1, 0, 1, 0};

bool cell[HEIGHT][WIDTH];
uint16_t hue[HEIGHT][WIDTH];
int8_t ax, ay;
uint8_t dir;
uint16_t steps, hueCounter;
bool holding;
uint32_t lastStep, holdAt;

// Brent's cycle detection: feed() the state hash after every step; it returns
// true as soon as a state repeats (it compares against a checkpoint that is
// refreshed at powers of two).
struct Brent {
  uint64_t snap;
  uint32_t power, lam;
  void start(uint64_t h) {
    snap = h;
    power = 1;
    lam = 0;
  }
  bool feed(uint64_t h) {
    if (h == snap) return true;
    if (++lam == power) {
      snap = h;
      power *= 2;
      lam = 0;
    }
    return false;
  }
};
Brent brent;
uint32_t runs = 0, cycles = 0, capped = 0; // stats for the sim

uint64_t stateHash() {
  uint64_t bits = 0;
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++)
      if (cell[y][x]) bits |= 1ULL << (y * WIDTH + x);
  uint64_t h = bits * 0x9E3779B97F4A7C15ULL;
  h ^= ((uint64_t)ax << 40) ^ ((uint64_t)ay << 48) ^ ((uint64_t)dir << 56);
  return h ^ (bits >> 7);
}

void reset(uint32_t now) {
  memset(cell, 0, sizeof(cell));
  memset(hue, 0, sizeof(hue));
  ax = 3 + random(2);
  ay = 3 + random(2);
  dir = random(4);
  steps = 0;
  hueCounter = 0;
  holding = false;
  lastStep = now;
  brent.start(stateHash());
  runs++;
}

void step(uint32_t now) {
  if (!cell[ay][ax]) {
    dir = (dir + 1) & 3;
    cell[ay][ax] = true;
    hue[ay][ax] = HUE_START + (uint16_t)(((uint32_t)hueCounter * HUE_STEP) % HUE_SPAN);
    hueCounter++;
  } else {
    dir = (dir + 3) & 3;
    cell[ay][ax] = false;
  }
  ax = (ax + DX[dir] + WIDTH) % WIDTH;
  ay = (ay + DY[dir] + HEIGHT) % HEIGHT;
  steps++;
  if (brent.feed(stateHash())) {
    cycles++;
    holding = true;
    holdAt = now;
    return;
  }
  if (steps >= MAX_STEPS) {
    capped++;
    holding = true;
    holdAt = now;
  }
}

void draw(uint32_t now) {
  if (holding) {
    if (now - holdAt >= HOLD_MS) reset(now);
  } else {
    while (now - lastStep >= STEP_MS && !holding) {
      lastStep += STEP_MS;
      if (now - lastStep > 500) lastStep = now;
      step(lastStep);
    }
  }
  pixels.clear();
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++)
      if (cell[y][x]) setXY(x, y, pixels.ColorHSV(hue[y][x], 255, 220));
  const bool on = holding || ((now / 130) % 2 == 0);
  setXY(ax, ay, on ? pixels.Color(255, 0, 0) : pixels.Color(110, 0, 0));
}
} // namespace langton

extern const Mode mode_langton = {"langton",      "Langton's ant", GROUP_SIMS, true,
                                  langton::reset, langton::draw,   nullptr,    nullptr};
