// Auto Breakout: three rows of colored bricks at the top, a 3-pixel paddle on
// the bottom row that tracks the ball. The ball moves diagonally or straight; it bounces
// off walls, bricks (which break) and the paddle (the hit position sets the
// new direction; the AI picks the pixel that reaches a brick soonest). A cleared wall gets a rainbow flash, a miss a red flash,
// then a new game starts.
#include "../mode.h"
#include "presets.h"

namespace breakout {

static const uint32_t STEP_MS = 110;
static const uint8_t BRICK_ROWS = 3;
static const uint8_t PADDLE_W = 3;
static const uint8_t PADDLE_Y = HEIGHT - 1;
// The paddle may hang one pixel off either edge, so its middle (straight
// shot) pixel can reach columns 0 and 7; otherwise corner bricks are often
// unreachable on such a small board.
static const int8_t PAD_MIN = -1;
static const int8_t PAD_MAX = WIDTH - PADDLE_W + 1;
static const uint32_t END_MS = 1600;
static const uint16_t STALL_STEPS = 250; // ~27 s with no brick broken -> new game
static const uint8_t MISS_CHANCE = 60;   // 1 in N returns the AI misjudges (a rare miss)

enum Phase : uint8_t { PLAY, CLEARED, MISSED };

bool brick[BRICK_ROWS][WIDTH];
int8_t bx, by, dx, dy;
int8_t padX;       // leftmost paddle pixel
int8_t aimErr = 0; // AI error for the current descent
int8_t aimOff = 1; // tie-break rotation for the AI's choice of paddle pixel
Phase phase = PLAY;
uint32_t lastStep = 0, phaseAt = 0, halfStepAt = 0;
uint16_t sinceBreak = 0;
uint32_t clears = 0, misses = 0, stalls = 0, broken = 0; // stats for the sim

// Brick colors per row (saturated, two channels max).
const uint8_t ROW_RGB[BRICK_ROWS][3] = {{255, 0, 60}, {255, 120, 0}, {0, 220, 70}};

uint8_t bricksLeft() {
  uint8_t n = 0;
  for (uint8_t y = 0; y < BRICK_ROWS; y++)
    for (uint8_t x = 0; x < WIDTH; x++) n += brick[y][x];
  return n;
}

void newAim() {
  aimErr = (random(MISS_CHANCE) == 0) ? (random(2) ? 3 : -3) : 0;
  aimOff = random(PADDLE_W);
}

void reset(uint32_t now) {
  for (uint8_t y = 0; y < BRICK_ROWS; y++)
    for (uint8_t x = 0; x < WIDTH; x++) brick[y][x] = true;
  padX = (WIDTH - PADDLE_W) / 2;
  bx = padX + 1;
  by = PADDLE_Y - 1;
  dx = random(2) ? 1 : -1;
  dy = -1;
  phase = PLAY;
  lastStep = now;
  halfStepAt = now;
  sinceBreak = 0;
  newAim();
}

// Where the ball will meet the paddle row (walls only): the column it sits
// in on the row above (fromX) and the paddle column it drops into (hitX).
void predictLanding(int8_t &fromX, int8_t &hitX) {
  int8_t x = bx, y = by, vx = dx, vy = dy;
  for (uint8_t guard = 0; guard < 40; guard++) {
    if (y + vy < 0) vy = 1;
    if (vx != 0 && (x + vx < 0 || x + vx >= WIDTH)) vx = -vx;
    if (vy > 0 && y == PADDLE_Y - 1) break;
    x += vx;
    y += vy;
  }
  fromX = x;
  hitX = x + vx;
}

// Steps until a ball leaving (x, PADDLE_Y-1) upward with direction vx hits a
// brick (bricks only, walls bounce). 255 = comes back down without a hit.
uint8_t stepsToBrick(int8_t x, int8_t vx) {
  int8_t y = PADDLE_Y - 1, vy = -1;
  if (vx == 0) { // straight up: first brick in the column, else a 'parity change' shot
    for (int8_t by2 = BRICK_ROWS - 1; by2 >= 0; by2--)
      if (brick[by2][x]) return (uint8_t)(y - by2);
    return 254; // glances off the top at random: better than a sure non-hit
  }
  for (uint8_t n = 1; n < 30; n++) {
    if (y + vy < 0) vy = 1;
    if (x + vx < 0 || x + vx >= WIDTH) vx = -vx;
    const int8_t nx = x + vx, ny = y + vy;
    if (ny < BRICK_ROWS && brick[ny][nx]) return n;
    if (ny >= PADDLE_Y) return 255;
    x = nx;
    y = ny;
  }
  return 255;
}

// The AI picks which paddle pixel to hit with (left / middle / right =
// ball leaves left / straight / right) by looking ahead for the soonest brick.
void movePaddle() {
  int8_t fromX, hitX;
  predictLanding(fromX, hitX);
  int bestPad = -1;
  uint8_t bestSteps = 255;
  for (uint8_t k = 0; k < PADDLE_W; k++) {
    const uint8_t off = (k + aimOff) % PADDLE_W; // rotate start: random tie-break
    const int pad = hitX - off;
    if (pad < PAD_MIN || pad > PAD_MAX) continue;
    const int8_t vx = off == 0 ? -1 : (off == PADDLE_W - 1 ? 1 : 0);
    const uint8_t st = stepsToBrick(hitX, vx);
    if (bestPad < 0 || st < bestSteps) {
      bestPad = pad;
      bestSteps = st;
    }
  }
  int target = (bestPad < 0 ? hitX - 1 : bestPad) + aimErr;
  if (target < PAD_MIN) target = PAD_MIN;
  if (target > PAD_MAX) target = PAD_MAX;
  if (padX < target)
    padX++;
  else if (padX > target)
    padX--;
}

void stepBall(uint32_t now) {
  if (by + dy < 0) {
    dy = 1;
    if (dx == 0) dx = random(2) ? 1 : -1; // straight shot glances off the top
  }
  if (dx != 0 && (bx + dx < 0 || bx + dx >= WIDTH)) dx = -dx;
  const int8_t nx = bx + dx, ny = by + dy;
  if (ny < BRICK_ROWS && brick[ny][nx]) {
    brick[ny][nx] = false;
    broken++;
    sinceBreak = 0;
    dy = -dy;
    // A straight shot glances off diagonally. This is what lets the ball
    // change its checkerboard parity and reach every brick.
    if (dx == 0) dx = random(2) ? 1 : -1;
    if (bricksLeft() == 0) {
      phase = CLEARED;
      phaseAt = now;
      clears++;
    }
    return; // bounce in place this step
  }
  if (ny == PADDLE_Y) {
    if (nx >= padX && nx < padX + PADDLE_W) {
      // Left pixel sends it left, right pixel right, the middle one straight
      // up. Pure diagonals never change the (x+y) parity of the ball, so
      // without straight shots half the bricks would be unreachable.
      const int8_t hit = nx - padX;
      dx = hit == 0 ? -1 : (hit == PADDLE_W - 1 ? 1 : 0);
      bx = nx; // the ball rebounds from where it met the paddle
      dy = -1;
      newAim();
      return;
    }
    bx = nx;
    by = ny;
    phase = MISSED;
    phaseAt = now;
    misses++;
    return;
  }
  bx = nx;
  by = ny;
  if (++sinceBreak >= STALL_STEPS) { // ball stuck in a brick-free orbit
    stalls++;
    phase = MISSED;
    phaseAt = now;
  }
}

void draw(uint32_t now) {
  if (phase == PLAY) {
    // The paddle moves twice per ball step so it can keep up.
    if (now - halfStepAt >= STEP_MS / 2) {
      halfStepAt = now;
      movePaddle();
    }
    if (now - lastStep >= STEP_MS) {
      lastStep = now;
      stepBall(now);
    }
  } else if (now - phaseAt >= END_MS) {
    reset(now);
  }

  pixels.clear();
  if (phase == CLEARED) {
    // Rainbow sweep celebration.
    for (uint8_t y = 0; y < HEIGHT; y++)
      for (uint8_t x = 0; x < WIDTH; x++)
        setXY(x, y,
              pixels.ColorHSV((uint16_t)((x + y) * 4096 + now * 40), 255,
                              (y + now / 60) % 2 ? 255 : 90));
    return;
  }
  for (uint8_t y = 0; y < BRICK_ROWS; y++)
    for (uint8_t x = 0; x < WIDTH; x++)
      if (brick[y][x]) setXY(x, y, pixels.Color(ROW_RGB[y][0], ROW_RGB[y][1], ROW_RGB[y][2]));
  const bool redFlash = phase == MISSED && ((now - phaseAt) / 150) % 2 == 0;
  for (uint8_t i = 0; i < PADDLE_W; i++)
    setXY(padX + i, PADDLE_Y, redFlash ? pixels.Color(255, 0, 0) : pixels.Color(0, 90, 255));
  setXY(bx, by, pixels.Color(255, 200, 0));
}

bool finished() {
  return phase != PLAY;
}

bool won() {
  return phase == CLEARED;
}

// Show mode: keep only `id` bricks (scattered by the seeded rng), ball at the
// paddle as after reset().
void showPreset(uint8_t id, uint32_t now) {
  uint8_t keep = id < 1 ? 1 : (id > BRICK_ROWS * WIDTH ? BRICK_ROWS * WIDTH : id);
  for (uint8_t y = 0; y < BRICK_ROWS; y++)
    for (uint8_t x = 0; x < WIDTH; x++) brick[y][x] = false;
  while (keep) {
    const uint8_t y = random(BRICK_ROWS), x = random(WIDTH);
    if (brick[y][x]) continue;
    brick[y][x] = true;
    keep--;
  }
  lastStep = now;
  halfStepAt = now;
  sinceBreak = 0;
}
} // namespace breakout

extern const Mode mode_breakout = {"breakout",      "Breakout",     GROUP_GAMES,        true,
                                   breakout::reset, breakout::draw, breakout::finished, nullptr};
