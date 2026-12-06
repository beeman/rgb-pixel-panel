// Flappy Pixel: a yellow dot at column 2 flaps through green pipes that scroll
// left, each with a 2-row gap. Gravity drops the dot one row every second
// tick; a flap lifts it one row. The AI holds the dot inside the next gap.
// After MIN_SCORE_FOR_MISS pipes it sometimes "chokes" (aims away from the
// gap) so the run ends in a crash for drama: bird flashes red, then a new run.
#include "../mode.h"

namespace flappy {

static const uint8_t BIRD_X = 2;
static const uint32_t TICK_MS = 100;    // physics tick
static const uint8_t TICKS_PER_COL = 3; // pipes scroll one column per 3 ticks
static const uint8_t PIPE_SPACING = 4;  // columns between pipes
static const uint8_t GAP = 2;           // rows
static const uint8_t MIN_SCORE_FOR_MISS = 6;
static const uint8_t MISS_ONE_IN = 5; // per new pipe once the score is decent
static const uint32_t CRASH_MS = 1500;

struct Pipe {
  bool on;
  int8_t x, gapY;
  bool passed, doomed;
};

Pipe pipes[3];
int8_t birdY;
uint8_t fall; // non-flap ticks since the last drop (0..1)
uint8_t colTick;
uint16_t score;
bool crashed;
uint32_t lastTick, crashAt;
uint32_t runs = 0, crashes = 0, bestScore = 0, lowCrashes = 0; // stats for the sim
int8_t lastGap = 3;

void spawnPipe() {
  for (auto &p : pipes) {
    if (p.on) continue;
    int g = lastGap + (int)random(9) - 4;
    if (g < 0) g = 0;
    if (g > HEIGHT - GAP) g = HEIGHT - GAP;
    lastGap = g;
    p.on = true;
    p.x = WIDTH;
    p.gapY = g;
    p.passed = false;
    p.doomed = score >= MIN_SCORE_FOR_MISS && random(MISS_ONE_IN) == 0;
    return;
  }
}

void reset(uint32_t now) {
  for (auto &p : pipes) p.on = false;
  birdY = 3;
  fall = 0;
  colTick = 0;
  score = 0;
  crashed = false;
  lastTick = now;
  lastGap = 3;
  runs++;
}

const Pipe *nextPipe() {
  const Pipe *best = nullptr;
  for (auto &p : pipes)
    if (p.on && p.x >= BIRD_X && (!best || p.x < best->x)) best = &p;
  return best;
}

bool wantFlap() {
  const Pipe *p = nextPipe();
  int target = 3;
  if (p) {
    target = p->gapY;
    if (p->doomed && p->x - BIRD_X <= 3) {
      target = p->gapY >= 3 ? 0 : p->gapY + GAP + 2; // away from the gap
      if (target > HEIGHT - 1) target = HEIGHT - 1;
    }
  }
  return birdY > target + 1 || (birdY == target + 1 && fall == 1);
}

bool hitsPipe() {
  for (auto &p : pipes)
    if (p.on && p.x == BIRD_X && (birdY < p.gapY || birdY >= p.gapY + GAP)) return true;
  return false;
}

void crash(uint32_t now) {
  crashed = true;
  crashAt = now;
  crashes++;
  if (score < MIN_SCORE_FOR_MISS) lowCrashes++;
  if (score > bestScore) bestScore = score;
}

void tick(uint32_t now) {
  if (wantFlap()) {
    if (birdY > 0) birdY--;
    fall = 0;
  } else if (++fall >= 2) {
    fall = 0;
    birdY++;
  }
  if (birdY >= HEIGHT) { // hit the ground (only when it chokes low)
    birdY = HEIGHT - 1;
    crash(now);
    return;
  }
  if (hitsPipe()) {
    crash(now);
    return;
  }
  if (++colTick >= TICKS_PER_COL) {
    colTick = 0;
    bool anyFar = false, any = false;
    for (auto &p : pipes) {
      if (!p.on) continue;
      any = true;
      p.x--;
      if (p.x < 0)
        p.on = false;
      else if (p.x > WIDTH - 1 - PIPE_SPACING)
        anyFar = true;
      if (p.on && !p.passed && p.x < BIRD_X) {
        p.passed = true;
        score++;
      }
    }
    if (!any || !anyFar) spawnPipe();
    if (hitsPipe()) crash(now);
  }
}

void draw(uint32_t now) {
  if (crashed) {
    if (now - crashAt >= CRASH_MS) reset(now);
  } else {
    while (now - lastTick >= TICK_MS && !crashed) {
      lastTick += TICK_MS;
      if (now - lastTick > 500) lastTick = now;
      tick(lastTick);
    }
  }
  pixels.clear();
  for (auto &p : pipes) {
    if (!p.on) continue;
    for (uint8_t y = 0; y < HEIGHT; y++) {
      if (y >= p.gapY && y < p.gapY + GAP) continue;
      const bool cap = (y == p.gapY - 1) || (y == p.gapY + GAP);
      setXY(p.x, y, cap ? pixels.Color(0, 255, 90) : pixels.Color(0, 170, 30));
    }
  }
  const bool flash = crashed && ((now - crashAt) / 150) % 2 == 0;
  setXY(BIRD_X, birdY, flash ? pixels.Color(255, 0, 0) : pixels.Color(255, 170, 0));
}

bool finished() {
  return crashed;
}
} // namespace flappy

extern const Mode mode_flappy = {"flappy",      "Flappy",     GROUP_GAMES,      true,
                                 flappy::reset, flappy::draw, flappy::finished, nullptr};
