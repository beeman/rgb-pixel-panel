// Snake (self-playing). BFS to food only if, after eating, the snake can still
// reach its own tail; otherwise it follows its tail on a long path. A loop
// breaker (position hash history + hunger timer) picks a different safe move
// so it never sits in the same loop; if truly stuck it flashes red and resets.
//
// This logic is unchanged from the single-file sketch (tests/sim.cpp checks
// the 10k-game AI stats stay identical).
#include "../mode.h"
#include "presets.h"

namespace snake {
static const int8_t DX[4] = {1, -1, 0, 0};
static const int8_t DY[4] = {0, 0, 1, -1};

int8_t snX[NUM_LEDS + 1]; // index 0 = head
int8_t snY[NUM_LEDS + 1];
uint8_t snLen = 0;
bool snOcc[HEIGHT][WIDTH]; // [y][x]
int8_t foodX = 0, foodY = 0;
uint8_t snDir = 0;
uint32_t snLastStep = 0;
uint32_t snDeadUntil = 0; // >0: showing the game-over flash

static const uint8_t SN_HIST = 64;
static const uint16_t SN_HUNGER = 3 * 64; // steps without a meal -> break loop
uint32_t snHist[SN_HIST];
uint8_t snHistN = 0, snHistI = 0;
uint16_t snStepsSinceEat = 0;
uint16_t snLoopBreaks = 0; // times we forced a different move
uint16_t snLoopDeaths = 0; // times we reset because the loop had no alternative

bool placeFood() {
  if (snLen >= NUM_LEDS) {
    return false;
  }
  uint8_t pick = random(NUM_LEDS - snLen);
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      if (!snOcc[y][x]) {
        if (pick == 0) {
          foodX = x;
          foodY = y;
          return true;
        }
        pick--;
      }
    }
  }
  return false;
}

void snakeReset(uint32_t now) {
  memset(snOcc, 0, sizeof(snOcc));
  snLen = 3;
  for (uint8_t i = 0; i < snLen; i++) { // head at (3,4), body trailing left
    snX[i] = 3 - i;
    snY[i] = 4;
    snOcc[4][3 - i] = true;
  }
  snDir = 0;
  snDeadUntil = 0;
  snLastStep = now;
  snHistN = 0;
  snHistI = 0;
  snStepsSinceEat = 0;
  placeFood();
}

// Free cells reachable from (sx,sy) given an occupancy grid. Bounds-safe.
// The start cell is counted even if it is marked occupied (the head sits there).
uint8_t floodArea(bool occ[HEIGHT][WIDTH], int8_t sx, int8_t sy) {
  bool seen[HEIGHT][WIDTH];
  memset(seen, 0, sizeof(seen));
  int8_t stx[NUM_LEDS], sty[NUM_LEDS];
  uint8_t sp = 0, count = 0;
  stx[sp] = sx;
  sty[sp] = sy;
  sp++;
  seen[sy][sx] = true;
  while (sp > 0) {
    sp--;
    const int8_t cx = stx[sp], cy = sty[sp];
    count++;
    for (uint8_t d = 0; d < 4; d++) {
      const int8_t nx = cx + DX[d], ny = cy + DY[d];
      if (nx < 0 || ny < 0 || nx >= WIDTH || ny >= HEIGHT) continue;
      if (occ[ny][nx] || seen[ny][nx]) continue;
      seen[ny][nx] = true;
      stx[sp] = nx;
      sty[sp] = ny;
      sp++; // each cell is pushed at most once, so sp <= 64
    }
  }
  return count;
}

// ---- Snake AI (BFS to food, tail-safety, loop breaker) ---------------------
// All working memory is static / on-stack. No heap. Cheap enough for 8x8.

static int8_t vX[NUM_LEDS + 1], vY[NUM_LEDS + 1];
static uint8_t vLen;
static bool vOcc[HEIGHT][WIDTH];
static int8_t bfsScratchX[NUM_LEDS], bfsScratchY[NUM_LEDS];

static uint32_t snakeHash() {
  uint32_t h = 2166136261u;
  auto mix = [&](uint32_t v) {
    h ^= v;
    h *= 16777619u;
  };
  mix((uint8_t)snX[0]);
  mix((uint8_t)snY[0]);
  mix(snDir);
  mix(snLen);
  mix((uint8_t)foodX);
  mix((uint8_t)foodY);
  uint64_t bits = 0;
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      if (snOcc[y][x]) bits |= 1ULL << (y * WIDTH + x);
    }
  }
  mix((uint32_t)bits);
  mix((uint32_t)(bits >> 32));
  return h;
}

static bool histContains(uint32_t h) {
  for (uint8_t i = 0; i < snHistN; i++) {
    if (snHist[i] == h) return true;
  }
  return false;
}

static void histPush(uint32_t h) {
  snHist[snHistI] = h;
  snHistI = (snHistI + 1) % SN_HIST;
  if (snHistN < SN_HIST) snHistN++;
}

static bool snakeLegal(int8_t hx, int8_t hy, int8_t tx, int8_t ty, const bool occ[HEIGHT][WIDTH],
                       uint8_t d, int8_t &nx, int8_t &ny, bool &eats) {
  nx = hx + DX[d];
  ny = hy + DY[d];
  if (nx < 0 || ny < 0 || nx >= WIDTH || ny >= HEIGHT) return false;
  eats = (nx == foodX && ny == foodY);
  const bool isTail = (nx == tx && ny == ty);
  if (occ[ny][nx] && !(isTail && !eats)) return false;
  return true;
}

// BFS from (sx,sy) to (tx,ty). The start may be occupied (the head). The goal
// is always walkable (food, or the tail). Body cells in occ are obstacles.
// On success, out[0..n) is the path after the start (out[n-1] is the goal)
// and the return is n. Returns -1 if unreachable.
static int bfsPath(const bool occ[HEIGHT][WIDTH], int sx, int sy, int tx, int ty, int8_t outX[],
                   int8_t outY[]) {
  if (sx == tx && sy == ty) return 0;
  int8_t came[HEIGHT][WIDTH]; // dir that entered this cell; -2 = unseen
  memset(came, -2, sizeof(came));
  uint8_t qx[NUM_LEDS], qy[NUM_LEDS];
  uint8_t qh = 0, qt = 0;
  qx[qt] = (uint8_t)sx;
  qy[qt] = (uint8_t)sy;
  qt++;
  came[sy][sx] = -1;
  while (qh < qt) {
    const int cx = qx[qh], cy = qy[qh];
    qh++;
    for (uint8_t d = 0; d < 4; d++) {
      const int nx = cx + DX[d], ny = cy + DY[d];
      if (nx < 0 || ny < 0 || nx >= WIDTH || ny >= HEIGHT) continue;
      if (came[ny][nx] != -2) continue;
      if (!(nx == tx && ny == ty) && occ[ny][nx]) continue;
      came[ny][nx] = (int8_t)d;
      qx[qt] = (uint8_t)nx;
      qy[qt] = (uint8_t)ny;
      qt++;
      if (nx == tx && ny == ty) {
        qh = qt;
        break;
      }
    }
  }
  if (came[ty][tx] == -2) return -1;
  int n = 0;
  int cx = tx, cy = ty;
  while (!(cx == sx && cy == sy)) {
    n++;
    const int d = came[cy][cx];
    cx -= DX[d];
    cy -= DY[d];
  }
  cx = tx;
  cy = ty;
  for (int i = n - 1; i >= 0; i--) {
    outX[i] = (int8_t)cx;
    outY[i] = (int8_t)cy;
    const int d = came[cy][cx];
    cx -= DX[d];
    cy -= DY[d];
  }
  return n;
}

static bool canReach(const bool occ[HEIGHT][WIDTH], int sx, int sy, int tx, int ty) {
  return bfsPath(occ, sx, sy, tx, ty, bfsScratchX, bfsScratchY) >= 0;
}

static void virtLoad() {
  memcpy(vX, snX, sizeof(snX));
  memcpy(vY, snY, sizeof(snY));
  vLen = snLen;
  memcpy(vOcc, snOcc, sizeof(snOcc));
}

static void virtMoveTo(int8_t nx, int8_t ny) {
  const bool eats = (nx == foodX && ny == foodY);
  const int8_t tx = vX[vLen - 1], ty = vY[vLen - 1];
  if (!eats) {
    vOcc[ty][tx] = false;
  } else if (vLen < NUM_LEDS) {
    vLen++;
  }
  for (int i = vLen - 1; i > 0; i--) {
    vX[i] = vX[i - 1];
    vY[i] = vY[i - 1];
  }
  vX[0] = nx;
  vY[0] = ny;
  vOcc[ny][nx] = true;
}

// Follow path[0..n) from the real snake; after the last (eating) step the
// virtual head must still be able to reach the virtual tail.
static bool pathSafe(const int8_t *px, const int8_t *py, int n) {
  if (n <= 0) return false;
  virtLoad();
  for (int i = 0; i < n; i++) {
    virtMoveTo(px[i], py[i]);
  }
  return canReach(vOcc, vX[0], vY[0], vX[vLen - 1], vY[vLen - 1]);
}

// Pick a dir from dirs[0..n) with a score in sc[]. excludeLast skips snDir
// when some other option exists. maximize=true means higher score is better.
// Ties are broken by keeping snDir (if allowed) or at random if `rnd`.
static int pickScored(const int *dirs, const int *sc, int n, bool maximize, bool excludeLast,
                      bool rnd) {
  int use[4], nu = 0;
  for (int i = 0; i < n; i++) {
    if (excludeLast && dirs[i] == (int)snDir && n > 1) continue;
    use[nu++] = i;
  }
  if (nu == 0) {
    // only snDir was present and we excluded it
    return -1;
  }
  int best = use[0];
  int tied[4];
  tied[0] = dirs[use[0]];
  int nt = 1;
  for (int k = 1; k < nu; k++) {
    const int i = use[k];
    const bool better = maximize ? (sc[i] > sc[best]) : (sc[i] < sc[best]);
    const bool equal = (sc[i] == sc[best]);
    if (better) {
      best = i;
      tied[0] = dirs[i];
      nt = 1;
    } else if (equal) {
      tied[nt++] = dirs[i];
    }
  }
  if (!rnd) {
    // Prefer continuing in the current direction when it's tied for best.
    for (int i = 0; i < nt; i++) {
      if (tied[i] == (int)snDir) return tied[i];
    }
    return tied[0];
  }
  return tied[random(nt)];
}

// Returns a direction 0..3, or -1 if there is no legal move (or we're stuck
// in a loop with no alternative).
static int snakeChooseDir(bool breakLoop) {
  int foodD[4], foodL[4], nF = 0;
  int tailD[4], tailL[4], nT = 0;
  int areaD[4], areaS[4], nA = 0;
  int8_t pathX[NUM_LEDS], pathY[NUM_LEDS];

  for (uint8_t d = 0; d < 4; d++) {
    int8_t nx, ny;
    bool eats;
    if (!snakeLegal(snX[0], snY[0], snX[snLen - 1], snY[snLen - 1], snOcc, d, nx, ny, eats)) {
      continue;
    }

    // 1+2. Shortest path to food through this first step, then require that
    // after eating the virtual snake can still reach its own tail.
    int npath = 0;
    pathX[0] = nx;
    pathY[0] = ny;
    npath = 1;
    bool reachesFood = eats;
    if (!eats) {
      bool occ[HEIGHT][WIDTH];
      memcpy(occ, snOcc, sizeof(occ));
      occ[snY[snLen - 1]][snX[snLen - 1]] = false; // tail moves
      occ[ny][nx] = true;
      const int rest = bfsPath(occ, nx, ny, foodX, foodY, pathX + 1, pathY + 1);
      if (rest >= 0) {
        npath = 1 + rest;
        reachesFood = true;
      }
    }
    if (reachesFood && pathSafe(pathX, pathY, npath)) {
      foodD[nF] = d;
      foodL[nF] = npath;
      nF++;
    }

    // Occupancy after this single step, for tail-follow and flood fallback.
    virtLoad();
    virtMoveTo(nx, ny);
    areaD[nA] = d;
    areaS[nA] = floodArea(vOcc, vX[0], vY[0]);
    nA++;
    // 3. Follow the tail along a long-ish path: only moves that can still
    // reach the (new) tail, scored by Manhattan distance to it (go the long
    // way around rather than closing a tight loop).
    if (!eats && canReach(vOcc, vX[0], vY[0], vX[vLen - 1], vY[vLen - 1])) {
      tailD[nT] = d;
      tailL[nT] = abs(vX[0] - vX[vLen - 1]) + abs(vY[0] - vY[vLen - 1]);
      nT++;
    }
  }

  if (!breakLoop) {
    if (nF) return pickScored(foodD, foodL, nF, /*maximize=*/false, false, false);
    if (nT) return pickScored(tailD, tailL, nT, /*maximize=*/true, false, false);
    if (nA) return pickScored(areaD, areaS, nA, /*maximize=*/true, false, false);
    return -1;
  }

  // 4. Loop breaker: take a different safe move than last time, randomized
  // among the best of the highest tier that still has an alternative.
  int d = -1;
  if (nF) d = pickScored(foodD, foodL, nF, false, /*excludeLast=*/true, true);
  if (d < 0 && nT) d = pickScored(tailD, tailL, nT, true, true, true);
  if (d < 0 && nA) d = pickScored(areaD, areaS, nA, true, true, true);
  return d; // -1 means the only option was to keep looping -> die
}

// Returns false when there is no legal move, or the snake is stuck in a loop
// with no alternative (caller flashes red and resets).
bool snakeStep() {
  const uint32_t h = snakeHash();
  const bool breakLoop = histContains(h) || (snStepsSinceEat >= SN_HUNGER);
  const int bestDir = snakeChooseDir(breakLoop);
  if (bestDir < 0) {
    if (breakLoop) snLoopDeaths++;
    return false;
  }
  if (breakLoop) snLoopBreaks++;

  histPush(h);

  const int8_t tailX = snX[snLen - 1], tailY = snY[snLen - 1];
  const int8_t nx = snX[0] + DX[bestDir], ny = snY[0] + DY[bestDir];
  const bool eats = (nx == foodX && ny == foodY);
  snDir = (uint8_t)bestDir;
  if (!eats) {
    snOcc[tailY][tailX] = false;
    snStepsSinceEat++;
  } else if (snLen < NUM_LEDS) {
    snLen++;
    snStepsSinceEat = 0;
  }
  for (int i = snLen - 1; i > 0; i--) {
    snX[i] = snX[i - 1];
    snY[i] = snY[i - 1];
  }
  snX[0] = nx;
  snY[0] = ny;
  snOcc[ny][nx] = true;
  if (eats && !placeFood()) {
    return false; // board full: a win, then restart
  }
  return true;
}

void drawSnake(uint32_t now) {
  if (snDeadUntil) {
    if ((int32_t)(now - snDeadUntil) >= 0) {
      snakeReset(now);
    }
  } else if (now - snLastStep >= 140) {
    snLastStep = now;
    if (!snakeStep()) {
      snDeadUntil = now + 700;
    }
  }
  pixels.clear();
  const bool dead = snDeadUntil != 0;
  for (uint8_t i = 0; i < snLen; i++) {
    uint32_t c;
    if (dead) {
      c = pixels.Color(255, 0, 0);
    } else if (i == 0) {
      c = pixels.Color(180, 255, 60);
    } else {
      const uint8_t g = 200 - (uint16_t)(i * 150) / snLen;
      c = pixels.Color(0, g, 0);
    }
    setXY(snX[i], snY[i], c);
  }
  if (!dead) {
    setXY(foodX, foodY, pixels.Color(255, 0, 0));
  }
}

bool finished() {
  return snDeadUntil != 0;
}

uint8_t length() {
  return snLen;
}

// Show mode: a snake of `id` cells coiled along a serpentine path (bottom rows
// first, so the board looks mid-game), head at the far end, food placed by the
// (already seeded) rng. The AI is not touched.
void showPreset(uint8_t id, uint32_t now) {
  uint8_t n = id < 3 ? 3 : (id > 40 ? 40 : id);
  memset(snOcc, 0, sizeof(snOcc));
  snLen = n;
  int8_t px[NUM_LEDS], py[NUM_LEDS]; // path cell i, i = 0 is the tail end
  uint8_t k = 0;
  for (int8_t row = HEIGHT - 1; row >= 0 && k < n; row--) {
    const bool leftToRight = ((HEIGHT - 1 - row) % 2) == 0;
    for (int8_t c = 0; c < WIDTH && k < n; c++) {
      px[k] = leftToRight ? c : WIDTH - 1 - c;
      py[k] = row;
      k++;
    }
  }
  for (uint8_t i = 0; i < n; i++) { // snX[0] = head = last path cell
    snX[i] = px[n - 1 - i];
    snY[i] = py[n - 1 - i];
    snOcc[snY[i]][snX[i]] = true;
  }
  const int8_t ddx = snX[0] - snX[1], ddy = snY[0] - snY[1];
  snDir = ddx > 0 ? 0 : ddx < 0 ? 1 : ddy > 0 ? 2 : 3;
  snDeadUntil = 0;
  snLastStep = now;
  snHistN = 0;
  snHistI = 0;
  snStepsSinceEat = 0;
  placeFood();
}
} // namespace snake

extern const Mode mode_snake = {"snake",           "Snake",          GROUP_GAMES,     true,
                                snake::snakeReset, snake::drawSnake, snake::finished, nullptr};
