// Maze generator and solver. The 8x8 panel holds a 4x4-cell maze: cells sit
// on even pixels (0,2,4,6), the odd pixels between them are walls or doors,
// and row/column 7 is the outer wall. A randomized depth-first search carves
// it visibly (cyan head), then a BFS finds the shortest path from the green
// start (top-left) to the red exit (6,6) and a dot walks it, leaving a yellow
// trail. The solved maze pulses, then a new one is carved.
#include "../mode.h"

namespace maze {

static const uint32_t CARVE_MS = 70;
static const uint32_t WALK_MS = 120;
static const uint32_t DONE_MS = 1800;
static const uint8_t CELLS = 4; // 4x4 cells
static const uint8_t START_X = 0, START_Y = 0;
static const uint8_t EXIT_X = 6, EXIT_Y = 6;

static const int8_t DX[4] = {1, -1, 0, 0};
static const int8_t DY[4] = {0, 0, 1, -1};

enum Phase : uint8_t { CARVE, WALK, DONE };

bool open_[HEIGHT][WIDTH];
bool visited[CELLS][CELLS];
uint8_t stackX[CELLS * CELLS], stackY[CELLS * CELLS];
uint8_t sp = 0;
int8_t pathX[NUM_LEDS], pathY[NUM_LEDS];
int pathLen = 0; // cells after the start, ending at the exit; -1 = unsolvable
int walkIdx = 0; // how many path cells the dot has walked
Phase phase = CARVE;
uint32_t lastStep = 0, phaseAt = 0;
uint32_t mazes = 0, solved = 0; // stats for the sim

// BFS over open pixels; fills pathX/Y (start excluded). Returns length or -1.
int solve() {
  int8_t came[HEIGHT][WIDTH];
  memset(came, -2, sizeof(came));
  uint8_t qx[NUM_LEDS], qy[NUM_LEDS];
  uint8_t qh = 0, qt = 0;
  qx[qt] = START_X;
  qy[qt] = START_Y;
  qt++;
  came[START_Y][START_X] = -1;
  while (qh < qt) {
    const int cx = qx[qh], cy = qy[qh];
    qh++;
    if (cx == EXIT_X && cy == EXIT_Y) break;
    for (uint8_t d = 0; d < 4; d++) {
      const int nx = cx + DX[d], ny = cy + DY[d];
      if (nx < 0 || ny < 0 || nx >= WIDTH || ny >= HEIGHT) continue;
      if (!open_[ny][nx] || came[ny][nx] != -2) continue;
      came[ny][nx] = d;
      qx[qt] = nx;
      qy[qt] = ny;
      qt++;
    }
  }
  if (came[EXIT_Y][EXIT_X] == -2) return -1;
  int n = 0;
  for (int cx = EXIT_X, cy = EXIT_Y; came[cy][cx] >= 0;) {
    const int d = came[cy][cx];
    cx -= DX[d];
    cy -= DY[d];
    n++;
  }
  int i = n - 1;
  for (int cx = EXIT_X, cy = EXIT_Y; came[cy][cx] >= 0; i--) {
    pathX[i] = cx;
    pathY[i] = cy;
    const int d = came[cy][cx];
    cx -= DX[d];
    cy -= DY[d];
  }
  return n;
}

void reset(uint32_t now) {
  memset(open_, 0, sizeof(open_));
  memset(visited, 0, sizeof(visited));
  sp = 0;
  stackX[sp] = 0;
  stackY[sp] = 0;
  sp++;
  visited[0][0] = true;
  open_[0][0] = true;
  pathLen = 0;
  walkIdx = 0;
  phase = CARVE;
  lastStep = now;
  phaseAt = now;
  mazes++;
}

// One step of the recursive backtracker (iterative, explicit stack).
void carveStep(uint32_t now) {
  if (sp == 0) {
    pathLen = solve();
    if (pathLen > 0) solved++;
    phase = WALK;
    phaseAt = now;
    walkIdx = 0;
    return;
  }
  const uint8_t cx = stackX[sp - 1], cy = stackY[sp - 1];
  uint8_t opts[4], n = 0;
  for (uint8_t d = 0; d < 4; d++) {
    const int nx = cx + DX[d], ny = cy + DY[d];
    if (nx < 0 || ny < 0 || nx >= CELLS || ny >= CELLS || visited[ny][nx]) continue;
    opts[n++] = d;
  }
  if (n == 0) {
    sp--; // backtrack
    return;
  }
  const uint8_t d = opts[random(n)];
  const uint8_t nx = cx + DX[d], ny = cy + DY[d];
  open_[cy * 2 + DY[d]][cx * 2 + DX[d]] = true; // the door between the cells
  open_[ny * 2][nx * 2] = true;
  visited[ny][nx] = true;
  stackX[sp] = nx;
  stackY[sp] = ny;
  sp++;
}

void draw(uint32_t now) {
  switch (phase) {
  case CARVE:
    if (now - lastStep >= CARVE_MS) {
      lastStep = now;
      carveStep(now);
    }
    break;
  case WALK:
    if (now - lastStep >= WALK_MS) {
      lastStep = now;
      if (pathLen <= 0 || walkIdx >= pathLen) {
        phase = DONE;
        phaseAt = now;
      } else {
        walkIdx++;
      }
    }
    break;
  case DONE:
    if (now - phaseAt >= DONE_MS) reset(now);
    break;
  }

  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++)
      setXY(x, y, open_[y][x] ? 0 : pixels.Color(0, 25, 110)); // walls dim blue
  setXY(EXIT_X, EXIT_Y, pixels.Color(255, 0, 40));
  if (phase == CARVE) {
    if (sp) setXY(stackX[sp - 1] * 2, stackY[sp - 1] * 2, pixels.Color(0, 255, 200));
    setXY(START_X, START_Y, pixels.Color(0, 255, 0));
    return;
  }
  const uint8_t pulse = phase == DONE ? (uint8_t)(140 + 115 * (((now - phaseAt) / 200) % 2)) : 200;
  for (int i = 0; i < walkIdx && i < pathLen; i++)
    setXY(pathX[i], pathY[i], scaleRGB(255, 170, 0, pulse));
  setXY(START_X, START_Y, pixels.Color(0, 255, 0));
  if (phase == WALK && walkIdx > 0)
    setXY(pathX[walkIdx - 1], pathY[walkIdx - 1], pixels.Color(0, 255, 60));
}

bool finished() {
  return phase == DONE;
}
} // namespace maze

extern const Mode mode_maze = {"maze",      "Maze",     GROUP_GAMES,    true,
                               maze::reset, maze::draw, maze::finished, nullptr};
