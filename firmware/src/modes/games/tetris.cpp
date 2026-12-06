// Micro Tetris on 8x8 with small pieces: a domino (2 px), a straight
// tromino (3 px) and an L tromino (3 px). A simple AI scores every rotation
// and column (lines cleared, holes, height, bumpiness), then the piece
// visibly rotates and slides at the top and drops. Full rows flash and clear.
// When a new piece can't spawn the stack flashes red and a new game starts.
#include "../mode.h"
#include "presets.h"

namespace tetris {

static const uint32_t TICK_MS = 90;
static const uint32_t CLEAR_MS = 320;
static const uint32_t OVER_MS = 1600;
static const uint8_t SLOPPY_CHANCE = 7; // 1 in N pieces placed at a random legal spot

struct Shape {
  uint8_t n;
  int8_t c[3][2]; // (dx, dy)
};
// [type][rotation]; nrot[type] rotations each.
static const Shape SHAPES[3][4] = {
    {{2, {{0, 0}, {1, 0}}}, {2, {{0, 0}, {0, 1}}}},                 // domino
    {{3, {{0, 0}, {1, 0}, {2, 0}}}, {3, {{0, 0}, {0, 1}, {0, 2}}}}, // I3
    {{3, {{0, 0}, {0, 1}, {1, 1}}},
     {3, {{0, 0}, {1, 0}, {0, 1}}}, // L3
     {3, {{0, 0}, {1, 0}, {1, 1}}},
     {3, {{1, 0}, {0, 1}, {1, 1}}}}};
static const uint8_t NROT[3] = {2, 2, 4};
static const uint8_t TYPE_RGB[3][3] = {{0, 200, 255}, {255, 0, 170}, {255, 130, 0}};

enum Phase : uint8_t { FALL, CLEARING, OVER };

uint8_t board[HEIGHT][WIDTH]; // 0 empty, else type + 1
uint8_t pType, pRot, tRot;
int8_t pX, pY, tX;
bool aligned;
Phase phase = FALL;
uint8_t clearMask = 0; // bit y = row being cleared
uint32_t lastTick = 0, phaseAt = 0;
uint32_t pieces = 0, lines = 0, games = 0; // stats for the sim

bool fits(const uint8_t b[HEIGHT][WIDTH], uint8_t type, uint8_t rot, int x, int y) {
  const Shape &s = SHAPES[type][rot];
  for (uint8_t i = 0; i < s.n; i++) {
    const int cx = x + s.c[i][0], cy = y + s.c[i][1];
    if (cx < 0 || cx >= WIDTH || cy < 0 || cy >= HEIGHT) return false;
    if (b[cy][cx]) return false;
  }
  return true;
}

// Removes full rows from b; returns how many.
uint8_t clearRows(uint8_t b[HEIGHT][WIDTH]) {
  uint8_t n = 0;
  for (int y = HEIGHT - 1; y >= 0; y--) {
    bool full = true;
    for (uint8_t x = 0; x < WIDTH; x++) full = full && b[y][x];
    if (!full) continue;
    n++;
    for (int yy = y; yy > 0; yy--) memcpy(b[yy], b[yy - 1], WIDTH);
    memset(b[0], 0, WIDTH);
    y++; // re-check the row that moved down
  }
  return n;
}

int evaluate(uint8_t type, uint8_t rot, int x) {
  uint8_t b[HEIGHT][WIDTH];
  memcpy(b, board, sizeof(b));
  int y = 0;
  while (fits(b, type, rot, x, y + 1)) y++;
  const Shape &s = SHAPES[type][rot];
  for (uint8_t i = 0; i < s.n; i++) b[y + s.c[i][1]][x + s.c[i][0]] = type + 1;
  const int cleared = clearRows(b);
  int holes = 0, agg = 0, bump = 0, maxH = 0, prevH = -1;
  for (uint8_t cx = 0; cx < WIDTH; cx++) {
    int h = 0;
    bool seen = false;
    for (uint8_t cy = 0; cy < HEIGHT; cy++) {
      if (b[cy][cx]) {
        if (!seen) h = HEIGHT - cy;
        seen = true;
      } else if (seen) {
        holes++;
      }
    }
    agg += h;
    if (h > maxH) maxH = h;
    if (prevH >= 0) bump += abs(h - prevH);
    prevH = h;
  }
  return cleared * 120 - holes * 40 - agg * 3 - bump * 5 - maxH * 4 + y * 2; // prefer low drops
}

void planMove() {
  int best = -100000;
  uint8_t legalR[64];
  int8_t legalX[64];
  uint8_t nLegal = 0;
  tRot = pRot;
  tX = pX;
  for (uint8_t r = 0; r < NROT[pType]; r++) {
    for (int x = 0; x < WIDTH; x++) {
      if (!fits(board, pType, r, x, 0)) continue;
      if (nLegal < 64) {
        legalR[nLegal] = r;
        legalX[nLegal] = x;
        nLegal++;
      }
      const int sc = evaluate(pType, r, x) * 4 + (int)random(4); // random tie-break
      if (sc > best) {
        best = sc;
        tRot = r;
        tX = x;
      }
    }
  }
  if (nLegal && random(SLOPPY_CHANCE) == 0) {
    const uint8_t k = random(nLegal);
    tRot = legalR[k];
    tX = legalX[k];
  }
  aligned = false;
}

bool spawn() {
  pType = random(3);
  pRot = 0;
  pX = 3;
  pY = 0;
  if (!fits(board, pType, pRot, pX, pY)) return false;
  pieces++;
  planMove();
  return true;
}

void reset(uint32_t now) {
  memset(board, 0, sizeof(board));
  phase = FALL;
  lastTick = now;
  phaseAt = now;
  games++;
  if (!spawn()) phase = OVER;
}

void lockPiece(uint32_t now) {
  const Shape &s = SHAPES[pType][pRot];
  for (uint8_t i = 0; i < s.n; i++) board[pY + s.c[i][1]][pX + s.c[i][0]] = pType + 1;
  clearMask = 0;
  for (uint8_t y = 0; y < HEIGHT; y++) {
    bool full = true;
    for (uint8_t x = 0; x < WIDTH; x++) full = full && board[y][x];
    if (full) clearMask |= 1 << y;
  }
  if (clearMask) {
    phase = CLEARING;
    phaseAt = now;
    return;
  }
  if (!spawn()) {
    phase = OVER;
    phaseAt = now;
  }
}

void tick(uint32_t now) {
  if (phase == CLEARING) {
    if (now - phaseAt < CLEAR_MS) return;
    lines += clearRows(board);
    phase = FALL;
    if (!spawn()) {
      phase = OVER;
      phaseAt = now;
    }
    return;
  }
  if (phase == OVER) {
    if (now - phaseAt >= OVER_MS) reset(now);
    return;
  }
  if (!aligned) {
    if (pRot != tRot) {
      const uint8_t nr = (pRot + 1) % NROT[pType];
      if (fits(board, pType, nr, pX, pY))
        pRot = nr;
      else
        aligned = true; // blocked: just drop from here
      return;
    }
    if (pX != tX) {
      const int8_t nx = pX + (tX > pX ? 1 : -1);
      if (fits(board, pType, pRot, nx, pY))
        pX = nx;
      else
        aligned = true;
      return;
    }
    aligned = true;
  }
  if (fits(board, pType, pRot, pX, pY + 1))
    pY++;
  else
    lockPiece(now);
}

void draw(uint32_t now) {
  if (now - lastTick >= TICK_MS) {
    lastTick = now;
    tick(now);
  }
  pixels.clear();
  const bool blink = ((now - phaseAt) / 80) % 2 == 0;
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      const uint8_t t = board[y][x];
      if (!t) continue;
      uint32_t c = pixels.Color(TYPE_RGB[t - 1][0], TYPE_RGB[t - 1][1], TYPE_RGB[t - 1][2]);
      if (phase == CLEARING && (clearMask >> y) & 1) {
        c = blink ? pixels.Color(255, 230, 0) : pixels.Color(0, 0, 0);
      } else if (phase == OVER) {
        c = blink ? pixels.Color(255, 0, 0) : pixels.Color(70, 0, 0);
      }
      setXY(x, y, c);
    }
  }
  if (phase == FALL) {
    const Shape &s = SHAPES[pType][pRot];
    for (uint8_t i = 0; i < s.n; i++)
      setXY(pX + s.c[i][0], pY + s.c[i][1],
            pixels.Color(TYPE_RGB[pType][0], TYPE_RGB[pType][1], TYPE_RGB[pType][2]));
  }
}

bool finished() {
  return phase == OVER;
}

uint32_t linesCleared() {
  return lines;
}
bool toppedOut() {
  return phase == OVER;
}

// Show mode: `id` rows of garbage at the bottom, each full except a gap of 2 or
// 3 cells at a seeded-random column (a piece can fill it), then a fresh piece.
void showPreset(uint8_t id, uint32_t now) {
  const uint8_t h = id < 1 ? 1 : (id > HEIGHT - 2 ? HEIGHT - 2 : id);
  memset(board, 0, sizeof(board));
  for (uint8_t i = 0; i < h; i++) {
    const uint8_t y = HEIGHT - 1 - i;
    const uint8_t gapW = 2 + random(2);
    const uint8_t gapX = random(WIDTH - gapW + 1);
    for (uint8_t x = 0; x < WIDTH; x++)
      board[y][x] = (x >= gapX && x < gapX + gapW) ? 0 : (uint8_t)(1 + random(3));
  }
  phase = FALL;
  clearMask = 0;
  lastTick = now;
  phaseAt = now;
  if (!spawn()) {
    phase = OVER;
    phaseAt = now;
  }
}
} // namespace tetris

extern const Mode mode_tetris = {"tetris",      "Tetris",     GROUP_GAMES,      true,
                                 tetris::reset, tetris::draw, tetris::finished, nullptr};
