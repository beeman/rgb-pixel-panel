// Space Invaders: a 3x3 formation marches sideways, drops a row at each edge
// and speeds up as it thins out. The cyan ship at the bottom aims at the
// lowest invader, fires one shot at a time, and dodges bombs. Clear
// WAVES_TO_WIN waves (each one faster) and it's a win (rainbow); if the
// invaders land or a bomb hits the ship, it's a loss (red). Then a new game.
#include "../mode.h"

namespace invaders {

static const uint8_t COLS = 3, ROWS = 3, SPACING = 2;
static const uint8_t SHIP_Y = HEIGHT - 1;
static const uint8_t WAVES_TO_WIN = 3;
static const uint32_t BASE_STEP_MS = 480, STEP_PER_WAVE = 70, STEP_PER_DEAD = 25, MIN_STEP_MS = 130;
static const uint32_t BULLET_MS = 60, BOMB_MS = 150, SHIP_MS = 100, FIRE_COOLDOWN_MS = 220;
static const uint32_t BOMB_EVERY_MS = 1100, WAVE_PAUSE_MS = 900, END_MS = 1700;

enum Phase : uint8_t { PLAY, WAVE_CLEAR, WON, LOST };
struct Bomb {
  bool on;
  int8_t x, y;
};

bool alive[ROWS][COLS];
int8_t fx, fy, fdir;
int8_t shipX;
bool bulletOn;
int8_t bulletX, bulletY;
Bomb bombs[2];
uint8_t wave;
Phase phase = PLAY;
uint32_t tStep, tBullet, tBomb, tShip, tSpawn, tFire, phaseAt;
uint32_t wavesCleared = 0, wins = 0, losses = 0; // stats for the sim

// Row colors, top to bottom (saturated, no white).
static const uint8_t ROW_RGB[ROWS][3] = {{255, 0, 60}, {255, 110, 0}, {0, 230, 70}};

uint8_t aliveCount() {
  uint8_t n = 0;
  for (uint8_t r = 0; r < ROWS; r++)
    for (uint8_t c = 0; c < COLS; c++) n += alive[r][c];
  return n;
}

bool colAlive(uint8_t c) {
  for (uint8_t r = 0; r < ROWS; r++)
    if (alive[r][c]) return true;
  return false;
}

int8_t lowestRow(uint8_t c) { // -1 if the column is empty
  for (int8_t r = ROWS - 1; r >= 0; r--)
    if (alive[r][c]) return r;
  return -1;
}

void spawnWave(uint32_t now) {
  for (uint8_t r = 0; r < ROWS; r++)
    for (uint8_t c = 0; c < COLS; c++) alive[r][c] = true;
  fx = 1;
  fy = 0;
  fdir = 1;
  bulletOn = false;
  for (auto &b : bombs) b.on = false;
  tStep = tBullet = tBomb = tShip = tSpawn = tFire = now;
  phase = PLAY;
}

void reset(uint32_t now) {
  wave = 1;
  shipX = WIDTH / 2;
  spawnWave(now);
}

uint32_t stepMs() {
  const uint32_t base = BASE_STEP_MS - (uint32_t)(wave - 1) * STEP_PER_WAVE;
  const uint32_t dead = (uint32_t)(ROWS * COLS - aliveCount()) * STEP_PER_DEAD;
  return base > dead + MIN_STEP_MS ? base - dead : MIN_STEP_MS;
}

// Kill the invader under the bullet, if any.
void checkBulletHit() {
  if (!bulletOn) return;
  const int dx = bulletX - fx, dy = bulletY - fy;
  if (dx < 0 || dx % SPACING != 0 || dy < 0) return;
  const int c = dx / SPACING;
  if (c >= COLS || dy >= ROWS || !alive[dy][c]) return;
  alive[dy][c] = false;
  bulletOn = false;
}

bool landed() {
  for (uint8_t c = 0; c < COLS; c++) {
    const int8_t r = lowestRow(c);
    if (r >= 0 && fy + r >= SHIP_Y - 1) return true;
  }
  return false;
}

void formationStep(uint32_t now) {
  int8_t minC = COLS, maxC = -1;
  for (uint8_t c = 0; c < COLS; c++)
    if (colAlive(c)) {
      if (c < minC) minC = c;
      maxC = c;
    }
  if (maxC < 0) return;
  const int left = fx + minC * SPACING + fdir, right = fx + maxC * SPACING + fdir;
  if (left < 0 || right > WIDTH - 1) {
    fy++;
    fdir = -fdir;
  } else {
    fx += fdir;
  }
  checkBulletHit();
  if (landed()) {
    phase = LOST;
    phaseAt = now;
    losses++;
  }
}

bool danger(int8_t x) {
  for (auto &b : bombs)
    if (b.on && b.x == x && b.y >= SHIP_Y - 3) return true;
  return false;
}

void shipAI(uint32_t now) {
  int8_t move = 0;
  if (danger(shipX)) {
    const int8_t pref = (shipX < WIDTH / 2) ? 1 : -1;
    const int8_t opts[2] = {pref, (int8_t)-pref};
    for (int8_t d : opts) {
      const int8_t nx = shipX + d;
      if (nx >= 0 && nx < WIDTH && !danger(nx)) {
        move = d;
        break;
      }
    }
  } else {
    // Target: the column of the lowest invader (closest to the ship on ties).
    int bestRow = -1, bestDist = 99, targetX = shipX;
    for (uint8_t c = 0; c < COLS; c++) {
      const int8_t r = lowestRow(c);
      if (r < 0) continue;
      const int x = fx + c * SPACING;
      const int dist = abs(x - shipX);
      if (r > bestRow || (r == bestRow && dist < bestDist)) {
        bestRow = r;
        bestDist = dist;
        targetX = x;
      }
    }
    if (targetX > shipX)
      move = 1;
    else if (targetX < shipX)
      move = -1;
  }
  if (move && (!danger(shipX + move) || danger(shipX))) shipX += move;

  // Fire when lined up with a living invader column.
  const int dx = shipX - fx;
  if (!bulletOn && now - tFire >= FIRE_COOLDOWN_MS && dx >= 0 && dx % SPACING == 0 &&
      dx / SPACING < COLS && colAlive(dx / SPACING)) {
    bulletOn = true;
    bulletX = shipX;
    bulletY = SHIP_Y - 1;
    tFire = now;
    checkBulletHit();
  }
}

void spawnBomb() {
  for (auto &b : bombs) {
    if (b.on) continue;
    uint8_t cols[COLS], n = 0;
    for (uint8_t c = 0; c < COLS; c++)
      if (colAlive(c)) cols[n++] = c;
    if (!n) return;
    const uint8_t c = cols[random(n)];
    const int8_t y = fy + lowestRow(c) + 1;
    if (y >= SHIP_Y) return;
    b.on = true;
    b.x = fx + c * SPACING;
    b.y = y;
    return;
  }
}

void draw(uint32_t now) {
  if (phase == PLAY) {
    if (now - tShip >= SHIP_MS) {
      tShip = now;
      shipAI(now);
    }
    if (bulletOn && now - tBullet >= BULLET_MS) {
      tBullet = now;
      if (--bulletY < 0)
        bulletOn = false;
      else
        checkBulletHit();
    }
    if (now - tBomb >= BOMB_MS) {
      tBomb = now;
      for (auto &b : bombs) {
        if (!b.on) continue;
        b.y++;
        if (b.y == SHIP_Y && b.x == shipX) {
          phase = LOST;
          phaseAt = now;
          losses++;
          b.on = false;
        } else if (b.y >= HEIGHT) {
          b.on = false;
        }
      }
    }
    if (phase == PLAY && now - tSpawn >= BOMB_EVERY_MS - (uint32_t)(wave - 1) * 250) {
      tSpawn = now;
      spawnBomb();
    }
    if (phase == PLAY && now - tStep >= stepMs()) {
      tStep = now;
      formationStep(now);
    }
    if (phase == PLAY && aliveCount() == 0) {
      wavesCleared++;
      phaseAt = now;
      if (wave >= WAVES_TO_WIN) {
        phase = WON;
        wins++;
      } else {
        phase = WAVE_CLEAR;
      }
    }
  } else if (phase == WAVE_CLEAR) {
    if (now - phaseAt >= WAVE_PAUSE_MS) {
      wave++;
      spawnWave(now);
    }
  } else if (now - phaseAt >= END_MS) {
    reset(now);
  }

  pixels.clear();
  if (phase == WON) {
    for (uint8_t y = 0; y < HEIGHT; y++)
      for (uint8_t x = 0; x < WIDTH; x++)
        setXY(x, y,
              pixels.ColorHSV((uint16_t)((x + y) * 4096 + now * 40), 255,
                              (y + now / 70) % 2 ? 255 : 90));
    return;
  }
  if (phase == WAVE_CLEAR) { // wave counter: cyan dots, the next one blinking
    for (uint8_t i = 0; i < wave; i++) setXY(1 + i * 2, 3, pixels.Color(0, 200, 255));
    if (((now - phaseAt) / 150) % 2 == 0) setXY(1 + wave * 2, 3, pixels.Color(0, 200, 255));
    return;
  }
  const bool alt = (now / 300) % 2; // invaders "wiggle" by brightness
  for (uint8_t r = 0; r < ROWS; r++)
    for (uint8_t c = 0; c < COLS; c++)
      if (alive[r][c])
        setXY(fx + c * SPACING, fy + r,
              scaleRGB(ROW_RGB[r][0], ROW_RGB[r][1], ROW_RGB[r][2], alt ? 255 : 170));
  for (auto &b : bombs)
    if (b.on) setXY(b.x, b.y, pixels.Color(255, 0, 150));
  if (bulletOn) setXY(bulletX, bulletY, pixels.Color(255, 200, 0));
  const bool flash = phase == LOST && ((now - phaseAt) / 150) % 2 == 0;
  setXY(shipX, SHIP_Y, flash ? pixels.Color(255, 0, 0) : pixels.Color(0, 170, 255));
}

bool finished() {
  return phase == WON || phase == LOST;
}
} // namespace invaders

extern const Mode mode_invaders = {"invaders",      "Invaders",     GROUP_GAMES,        true,
                                   invaders::reset, invaders::draw, invaders::finished, nullptr};
