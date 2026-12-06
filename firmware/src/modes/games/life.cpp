// Conway's Game of Life on a wrapping (toroidal) 8x8 grid.
// Cells are colored by age: newborn green -> yellow -> orange -> red ->
// magenta for long-lived cells. Reseeds when the board empties, stagnates
// (still life), repeats a short cycle (hash of the last LIFE_HIST
// generations) or after LIFE_MAX_GEN generations.
#include "../mode.h"

namespace life {

// Age -> hue (Adafruit ColorHSV units). Age 1 = green (120 deg), -15 deg per
// generation through yellow/orange/red, ending at magenta (300 deg) by age 13.
static const uint16_t AGE_HUE_START = 21845; // 120 deg
static const uint16_t AGE_HUE_STEP = 2731;   // 15 deg
static const uint8_t AGE_MAX = 13;

uint8_t lifeCell[HEIGHT][WIDTH]; // 0 or 1, wrap-around edges
uint8_t lifeAge[HEIGHT][WIDTH];  // generations alive (1 = newborn), 0 = dead
uint64_t lifeHist[LIFE_HIST];
uint8_t lifeHistN = 0;
uint16_t lifeGen = 0;
uint16_t lifeSeeds = 0; // how many times it reseeded (stats for the sim)
uint32_t lifeLastAt = 0;

uint64_t lifeHash() {
  uint64_t h = 0;
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      if (lifeCell[y][x]) {
        h |= (1ULL << (y * WIDTH + x));
      }
    }
  }
  return h;
}

void lifeSeed() {
  memset(lifeCell, 0, sizeof(lifeCell));
  memset(lifeAge, 0, sizeof(lifeAge));
  for (uint8_t i = 0; i < 22; i++) {
    const uint8_t y = random(HEIGHT), x = random(WIDTH);
    lifeCell[y][x] = 1;
    lifeAge[y][x] = 1;
  }
  lifeHistN = 0;
  lifeGen = 0;
  lifeSeeds++;
  lifeHist[lifeHistN++] = lifeHash();
}

void lifeReset() {
  lifeSeed();
  lifeLastAt = 0;
}

int lifeNeighbors(int x, int y) {
  int n = 0;
  for (int dy = -1; dy <= 1; dy++) {
    for (int dx = -1; dx <= 1; dx++) {
      if (dx == 0 && dy == 0) {
        continue;
      }
      const int nx = (x + dx + WIDTH) % WIDTH;
      const int ny = (y + dy + HEIGHT) % HEIGHT;
      n += lifeCell[ny][nx];
    }
  }
  return n;
}

void lifeStep() {
  uint8_t next[HEIGHT][WIDTH];
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      const int n = lifeNeighbors(x, y);
      next[y][x] = lifeCell[y][x] ? (n == 2 || n == 3) : (n == 3);
    }
  }
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      if (!next[y][x]) {
        lifeAge[y][x] = 0;
      } else if (lifeAge[y][x] < 255) {
        lifeAge[y][x]++; // newborn: 0 -> 1, survivor: +1
      }
    }
  }
  memcpy(lifeCell, next, sizeof(next));
  lifeGen++;
  const uint64_t h = lifeHash();
  bool cycle = (h == 0);
  for (uint8_t i = 0; i < lifeHistN; i++) {
    if (lifeHist[i] == h) {
      cycle = true;
      break;
    }
  }
  if (cycle || lifeGen >= LIFE_MAX_GEN) {
    lifeSeed();
    return;
  }
  if (lifeHistN < LIFE_HIST) {
    lifeHist[lifeHistN++] = h;
  } else {
    memmove(lifeHist, lifeHist + 1, sizeof(uint64_t) * (LIFE_HIST - 1));
    lifeHist[LIFE_HIST - 1] = h;
  }
}

uint32_t ageColor(uint8_t age) {
  if (age < 1) age = 1;
  if (age > AGE_MAX) age = AGE_MAX;
  // Wraps below 0 into magenta (uint16 arithmetic), which is what we want.
  const uint16_t hue = (uint16_t)(AGE_HUE_START - (uint16_t)(age - 1) * AGE_HUE_STEP);
  return pixels.ColorHSV(hue, 255, 255);
}

void drawLife(uint32_t now) {
  if (lifeLastAt == 0 || now - lifeLastAt >= LIFE_STEP_MS) {
    if (lifeLastAt != 0) {
      lifeStep();
    }
    lifeLastAt = now;
  }
  pixels.clear();
  for (uint8_t y = 0; y < HEIGHT; y++) {
    for (uint8_t x = 0; x < WIDTH; x++) {
      if (lifeCell[y][x]) {
        setXY(x, y, ageColor(lifeAge[y][x]));
      }
    }
  }
}

void reset(uint32_t) {
  lifeReset();
}
} // namespace life

extern const Mode mode_life = {"life",      "Life",         GROUP_SIMS, true,
                               life::reset, life::drawLife, nullptr,    nullptr};
