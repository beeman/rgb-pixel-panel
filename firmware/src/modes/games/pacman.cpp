// Micro Pac-Man: a yellow pixel eats the dim dots of a small looping maze
// while one ghost chases it. Both use BFS: Pac-Man heads for the nearest dot
// through cells that are not next to the ghost (and flees when boxed in); the
// ghost BFS-chases Pac-Man most of the time and wanders otherwise, and moves a
// bit slower. Round ends when every dot is eaten (rainbow) or when Pac-Man is
// caught / makes no progress (red). Then a new round.
#include "../mode.h"

namespace pacman {

static const uint32_t PAC_MS = 170, GHOST_MS = 300, END_MS = 1600;
static const uint8_t GHOST_CHASE_PCT = 70;
static const uint8_t PAC_SLIP_ONE_IN = 40; // Pac-Man occasionally ignores the ghost
static const uint16_t STALL_STEPS = 120;   // pac steps without a dot -> round over

// '#' wall, '.' floor. Symmetric, every open cell is on at least one loop.
static const char *const MAP[HEIGHT] = {"........", ".##..##.", "........", "#.#..#.#",
                                        "#.#..#.#", "........", ".##..##.", "........"};
static const int8_t DX[4] = {1, -1, 0, 0};
static const int8_t DY[4] = {0, 0, 1, -1};

enum Phase : uint8_t { PLAY, CLEARED, CAUGHT };

bool open_[HEIGHT][WIDTH];
bool dot[HEIGHT][WIDTH];
int8_t px, py, gx, gy;
uint8_t dotsLeft;
uint16_t sinceDot;
bool chomp;
Phase phase = PLAY;
uint32_t tPac, tGhost, phaseAt;
uint32_t clears = 0, caught = 0, stalls = 0, rounds = 0; // stats for the sim

void loadMap() {
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++) open_[y][x] = MAP[y][x] == '.';
}

// BFS from (sx,sy) over open, unblocked cells. mode 0: nearest dot;
// mode 1: reach (tx,ty). Returns the first direction, -1 if unreachable,
// and writes the distance to `dist` (if non-null).
int bfs(int sx, int sy, const bool blocked[HEIGHT][WIDTH], int mode, int tx, int ty,
        int *dist = nullptr) {
  int8_t came[HEIGHT][WIDTH]; // direction used to enter the cell, -2 unseen
  memset(came, -2, sizeof(came));
  uint8_t qx[NUM_LEDS], qy[NUM_LEDS], depth[NUM_LEDS];
  uint8_t qh = 0, qt = 0;
  qx[qt] = sx;
  qy[qt] = sy;
  depth[qt] = 0;
  qt++;
  came[sy][sx] = -1;
  while (qh < qt) {
    const int cx = qx[qh], cy = qy[qh], d = depth[qh];
    qh++;
    const bool goal =
        (mode == 0) ? (dot[cy][cx] && !(cx == sx && cy == sy)) : (cx == tx && cy == ty);
    if (goal) {
      int x = cx, y = cy, first = -1;
      while (came[y][x] >= 0) {
        first = came[y][x];
        x -= DX[first];
        y -= DY[first];
      }
      if (dist) *dist = d;
      return first;
    }
    for (uint8_t k = 0; k < 4; k++) {
      const int nx = cx + DX[k], ny = cy + DY[k];
      if (nx < 0 || ny < 0 || nx >= WIDTH || ny >= HEIGHT) continue;
      if (!open_[ny][nx] || came[ny][nx] != -2 || blocked[ny][nx]) continue;
      came[ny][nx] = k;
      qx[qt] = nx;
      qy[qt] = ny;
      depth[qt] = d + 1;
      qt++;
    }
  }
  return -1;
}

void reset(uint32_t now) {
  loadMap();
  dotsLeft = 0;
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++) {
      dot[y][x] = open_[y][x];
      dotsLeft += dot[y][x];
    }
  px = 0;
  py = HEIGHT - 1;
  gx = 4;
  gy = 3;
  dot[py][px] = false;
  dotsLeft--;
  sinceDot = 0;
  phase = PLAY;
  tPac = tGhost = now;
  rounds++;
}

void checkCaught(uint32_t now) {
  if (phase == PLAY && px == gx && py == gy) {
    phase = CAUGHT;
    phaseAt = now;
    caught++;
  }
}

void pacStep(uint32_t now) {
  static const bool none[HEIGHT][WIDTH] = {};
  bool blocked[HEIGHT][WIDTH];
  memset(blocked, 0, sizeof(blocked));
  const bool slip = random(PAC_SLIP_ONE_IN) == 0;
  if (!slip) {
    for (uint8_t y = 0; y < HEIGHT; y++)
      for (uint8_t x = 0; x < WIDTH; x++)
        if (abs(x - gx) + abs(y - gy) <= 1 && !(x == px && y == py)) blocked[y][x] = true;
  }
  int d = bfs(px, py, blocked, 0, 0, 0);
  if (d < 0) { // boxed in: step to the neighbour farthest (by path) from the ghost
    int best = -1, bestDist = -1;
    for (uint8_t k = 0; k < 4; k++) {
      const int nx = px + DX[k], ny = py + DY[k];
      if (nx < 0 || ny < 0 || nx >= WIDTH || ny >= HEIGHT || !open_[ny][nx]) continue;
      int dist = 0;
      if (bfs(gx, gy, none, 1, nx, ny, &dist) < 0 && !(gx == nx && gy == ny)) dist = 99;
      if (nx == gx && ny == gy) dist = -1;
      dist = dist * 4 + (int)random(4);
      if (dist > bestDist) {
        bestDist = dist;
        best = k;
      }
    }
    d = best;
  }
  if (d >= 0) {
    px += DX[d];
    py += DY[d];
    chomp = !chomp;
    if (dot[py][px]) {
      dot[py][px] = false;
      dotsLeft--;
      sinceDot = 0;
    } else {
      sinceDot++;
    }
  }
  if (phase == PLAY && dotsLeft == 0) {
    phase = CLEARED;
    phaseAt = now;
    clears++;
    return;
  }
  if (sinceDot >= STALL_STEPS) {
    phase = CAUGHT;
    phaseAt = now;
    stalls++;
    return;
  }
  checkCaught(now);
}

void ghostStep(uint32_t now) {
  static const bool none[HEIGHT][WIDTH] = {};
  int d = -1;
  if ((int)random(100) < GHOST_CHASE_PCT) d = bfs(gx, gy, none, 1, px, py);
  if (d < 0) {
    int opts[4], n = 0;
    for (uint8_t k = 0; k < 4; k++) {
      const int nx = gx + DX[k], ny = gy + DY[k];
      if (nx >= 0 && ny >= 0 && nx < WIDTH && ny < HEIGHT && open_[ny][nx]) opts[n++] = k;
    }
    d = n ? opts[random(n)] : -1;
  }
  if (d >= 0) {
    gx += DX[d];
    gy += DY[d];
  }
  checkCaught(now);
}

void draw(uint32_t now) {
  if (phase == PLAY) {
    if (now - tPac >= PAC_MS) {
      tPac = now;
      pacStep(now);
    }
    if (phase == PLAY && now - tGhost >= GHOST_MS) {
      tGhost = now;
      ghostStep(now);
    }
  } else if (now - phaseAt >= END_MS) {
    reset(now);
  }

  pixels.clear();
  if (phase == CLEARED) {
    for (uint8_t y = 0; y < HEIGHT; y++)
      for (uint8_t x = 0; x < WIDTH; x++)
        if (open_[y][x])
          setXY(x, y,
                pixels.ColorHSV((uint16_t)((x + y) * 4096 + now * 40), 255,
                                (y + now / 70) % 2 ? 255 : 90));
    return;
  }
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++) {
      if (!open_[y][x])
        setXY(x, y, pixels.Color(0, 0, 90)); // walls: dim blue
      else if (dot[y][x])
        setXY(x, y, pixels.Color(70, 45, 0)); // dots: dim amber
    }
  const bool flash = phase == CAUGHT && ((now - phaseAt) / 150) % 2 == 0;
  setXY(gx, gy, pixels.Color(255, 0, 0));
  setXY(px, py,
        flash ? pixels.Color(255, 0, 0)
              : (chomp ? pixels.Color(255, 200, 0) : pixels.Color(255, 140, 0)));
}

bool finished() {
  return phase != PLAY;
}
} // namespace pacman

extern const Mode mode_pacman = {"pacman",      "Pac-Man",    GROUP_GAMES,      true,
                                 pacman::reset, pacman::draw, pacman::finished, nullptr};
