// AI Pong: two 2-pixel paddles (cyan left, magenta right) rally a ball that
// leaves a fading trail. Each paddle predicts where the ball arrives and aims
// to hit it with its top or bottom pixel (changing the angle); now and then
// it misjudges and misses. First to WIN_POINTS wins; the winner's half pulses,
// then a new match starts.
#include "../mode.h"

namespace pong {

static const uint32_t STEP_MS = 95;
static const uint8_t WIN_POINTS = 3;
static const uint32_t POINT_MS = 700;
static const uint32_t OVER_MS = 1800;
static const uint8_t MISS_CHANCE = 9; // 1 in N approaches the AI misjudges
static const uint8_t TRAIL = 4;

enum Phase : uint8_t { SERVE, PLAY, POINT, OVER };

int8_t padY[2]; // top pixel of each paddle; [0] = left (x=0), [1] = right (x=7)
int8_t bx, by, dx, dy;
int8_t trailX[TRAIL], trailY[TRAIL];
uint8_t score[2];
int8_t aimErr = 0, aimOff = 0; // current approach: error and which paddle pixel to use
Phase phase = SERVE;
uint32_t lastStep = 0, phaseAt = 0;
uint8_t lastScorer = 0;
uint32_t hits = 0, matches = 0; // stats for the sim

void serve(uint32_t now) {
  bx = 3 + random(2);
  by = 2 + random(4);
  dx = random(2) ? 1 : -1;
  dy = (int8_t)random(3) - 1;
  for (uint8_t i = 0; i < TRAIL; i++) {
    trailX[i] = -1;
    trailY[i] = -1;
  }
  aimErr = 0;
  aimOff = random(2);
  phase = PLAY;
  phaseAt = now;
}

void reset(uint32_t now) {
  padY[0] = padY[1] = 3;
  score[0] = score[1] = 0;
  lastStep = now;
  serve(now);
}

// Next row after a vertical move, bouncing off the top/bottom walls.
int8_t nextY(int8_t y, int8_t &vy) {
  int8_t ny = y + vy;
  if (ny < 0 || ny >= HEIGHT) {
    vy = -vy;
    ny = y + vy;
  }
  return ny;
}

// Row at which the ball will reach the given paddle's column.
int8_t predictY(uint8_t side) {
  int8_t x = bx, y = by, vx = dx, vy = dy;
  for (uint8_t guard = 0; guard < 16; guard++) {
    const int8_t ny = nextY(y, vy);
    const int8_t nx = x + vx;
    if ((side == 0 && nx <= 0) || (side == 1 && nx >= WIDTH - 1)) return ny;
    x = nx;
    y = ny;
  }
  return y;
}

void movePaddles() {
  const uint8_t side = dx < 0 ? 0 : 1; // paddle the ball is heading to
  int target = predictY(side) - aimOff + aimErr;
  if (target < 0) target = 0;
  if (target > HEIGHT - 2) target = HEIGHT - 2;
  if (padY[side] < target)
    padY[side]++;
  else if (padY[side] > target)
    padY[side]--;
  const uint8_t other = 1 - side; // drift back toward the middle
  if (padY[other] < 3)
    padY[other]++;
  else if (padY[other] > 3)
    padY[other]--;
}

void stepBall(uint32_t now) {
  for (uint8_t i = TRAIL - 1; i > 0; i--) {
    trailX[i] = trailX[i - 1];
    trailY[i] = trailY[i - 1];
  }
  trailX[0] = bx;
  trailY[0] = by;

  int8_t vy = dy;
  const int8_t ny = nextY(by, vy);
  dy = vy;
  const int8_t nx = bx + dx;
  if (nx <= 0 || nx >= WIDTH - 1) {
    const uint8_t side = nx <= 0 ? 0 : 1;
    if (ny >= padY[side] && ny <= padY[side] + 1) {
      // Hit: angle depends on which paddle pixel (sometimes flat).
      hits++;
      dx = -dx;
      dy = (ny == padY[side]) ? -1 : 1;
      if (random(5) == 0) dy = 0;
      by = ny;
      aimErr = (random(MISS_CHANCE) == 0) ? (random(2) ? 2 : -2) : 0;
      aimOff = random(2);
      return;
    }
    bx = nx; // miss: ball goes into the paddle column
    by = ny;
    lastScorer = 1 - side;
    score[lastScorer]++;
    phase = score[lastScorer] >= WIN_POINTS ? OVER : POINT;
    phaseAt = now;
    if (phase == OVER) matches++;
    return;
  }
  bx = nx;
  by = ny;
}

uint32_t sideColor(uint8_t side, uint8_t v) {
  return side == 0 ? scaleRGB(0, 170, 255, v) : scaleRGB(255, 0, 150, v);
}

void draw(uint32_t now) {
  if (now - lastStep >= STEP_MS) {
    lastStep = now;
    if (phase == PLAY) {
      movePaddles();
      stepBall(now);
    } else if (phase == POINT && now - phaseAt >= POINT_MS) {
      serve(now);
    } else if (phase == OVER && now - phaseAt >= OVER_MS) {
      reset(now);
    }
  }
  pixels.clear();
  if (phase == OVER) {
    // Winner's half pulses in its color, score dots on the bottom row.
    const uint8_t v = 90 + (uint8_t)(((now - phaseAt) / 4) % 120);
    const uint8_t x0 = lastScorer == 0 ? 0 : WIDTH / 2;
    const uint8_t x1 = x0 + WIDTH / 2;
    for (uint8_t y = 0; y < HEIGHT; y++)
      for (uint8_t x = x0; x < x1; x++) setXY(x, y, sideColor(lastScorer, v));
    return;
  }
  // Score: dim dots on the top row, left player's from the left edge in.
  for (uint8_t i = 0; i < score[0]; i++) setXY(1 + i, 0, sideColor(0, 50));
  for (uint8_t i = 0; i < score[1]; i++) setXY(WIDTH - 2 - i, 0, sideColor(1, 50));
  static const uint8_t TRAIL_V[TRAIL] = {110, 55, 25, 10};
  for (int8_t i = TRAIL - 1; i >= 0; i--) {
    if (trailX[i] >= 0) setXY(trailX[i], trailY[i], scaleRGB(255, 150, 0, TRAIL_V[i]));
  }
  for (uint8_t s = 0; s < 2; s++) {
    const uint8_t x = s == 0 ? 0 : WIDTH - 1;
    const bool flash = phase == POINT && s != lastScorer && ((now - phaseAt) / 120) % 2 == 0;
    const uint32_t c = flash ? pixels.Color(255, 0, 0) : sideColor(s, 255);
    setXY(x, padY[s], c);
    setXY(x, padY[s] + 1, c);
  }
  setXY(bx, by, pixels.Color(255, 190, 0));
}

bool finished() {
  return phase == OVER;
}
} // namespace pong

extern const Mode mode_pong = {"pong",      "Pong",     GROUP_GAMES,    true,
                               pong::reset, pong::draw, pong::finished, nullptr};
