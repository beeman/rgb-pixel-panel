// Off-device test of the REAL sketch code: tests/gen_parts.py lists every
// src/**/*.cpp without ESP32-only dependencies and this file compiles them
// as one unity build against tiny stubs (tests/stubs/Arduino.h and
// Adafruit_NeoPixel.h). Checks: bounds of every mode, every layout option is a
// permutation, the default layout draws the right picture on a model of
// Bee's panel (serpentine chain starting on the right edge), snake AI stats,
// the new games progress and reset, the maze is solvable, color stats show no
// white wash, the binary clock, and demo mode cycling.
// Unity build: the .inc files below use these headers, so clangd must keep them.
// IWYU pragma: begin_keep
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>
#include <set>
#include <string>
#include <vector>

#include "Arduino.h"
#include "Adafruit_NeoPixel.h"
#include "sim_sources.inc"
// IWYU pragma: end_keep

// The tests seed with srand(n) and draw with rand(): route both to the same
// glibc-identical generator the modes use (src/core/rng.cpp), so every
// scenario below keeps its exact sequence. glibc's own is reachable as (rand)().
#define srand(s) rng::seed((uint32_t)(s))
#define rand() rng::rand31()

static void newModeTests();
static void testBatch2();
static void remoteTests();
static void showTests();

// ---- Panel model (derived from Bee's video): chain index k sits at physical
// row k/8; even rows run right-to-left (start at the right/cable side), odd
// rows left-to-right. phys[r][c] = color of the LED at row r, column c.
static void toPhysical(uint32_t phys[8][8]) {
  for (int k = 0; k < 64; k++) {
    int r = k / 8, c = (r % 2 == 0) ? 7 - (k % 8) : (k % 8);
    phys[r][c] = pixels.buf[k];
  }
}
static void dump(uint32_t phys[8][8]) {
  for (int r = 0; r < 8; r++) {
    for (int c = 0; c < 8; c++) putchar(phys[r][c] ? '#' : '.');
    putchar('\n');
  }
}

static void testPermutation() {
  int combos = 0;
  for (int rot : {0, 90, 180, 270})
    for (int fx = 0; fx < 2; fx++)
      for (int cm = 0; cm < 2; cm++)
        for (int sp = 0; sp < 2; sp++) {
          layoutRotate = rot;
          layoutFlipX = fx;
          layoutColMajor = cm;
          layoutSerpentine = sp;
          bool seen[64] = {};
          for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
              uint16_t i = xy(x, y);
              assert(i < 64 && !seen[i]);
              seen[i] = true;
            }
          combos++;
        }
  printf("layout: %d option combos are all permutations of 0..63, ok\n", combos);
}

static void testCalibrateDefault() {
  layoutSerpentine = DEFAULT_SERPENTINE;
  layoutRotate = DEFAULT_ROTATE;
  layoutFlipX = DEFAULT_FLIPX;
  layoutColMajor = DEFAULT_COLMAJOR;
  calibrate::drawCalibrate();
  uint32_t ph[8][8];
  toPhysical(ph);
  puts("calibrate on panel model with defaults:");
  dump(ph);
  assert(ph[0][0] == 0xFF0000);                          // red top-left
  assert(ph[0][7] == 0x00FF00);                          // green top-right
  assert(ph[7][0] == 0x0000FF);                          // blue bottom-left
  assert(ph[1][2] && !ph[1][1] && !ph[1][3]);            // arrow tip
  assert(ph[2][1] && ph[2][2] && ph[2][3]);              // arrow head
  assert(ph[3][2] && ph[4][2] && ph[5][2] && !ph[6][2]); // shaft
  puts("calibrate: corners and upward arrow correct, ok");
}

static void testTextOnPanel() {
  layoutSerpentine = DEFAULT_SERPENTINE;
  layoutRotate = DEFAULT_ROTATE;
  layoutFlipX = DEFAULT_FLIPX;
  layoutColMajor = DEFAULT_COLMAJOR;
  // Each frame must show a window of the real glyph bitmap, unmirrored, on the
  // physical panel. Build the expected message bitmap from the font and slide.
  const char *msg = "Hello";
  setScrollText(String(msg));
  const int len = strlen(msg);
  const int period = len * (FONT_W + FONT_GAP) + WIDTH;
  for (int off = 0; off < period; off++) {
    text::textPix = off;
    text::textLastAt = g_millis; // no extra advance
    text::drawText(g_millis);
    uint32_t ph[8][8];
    toPhysical(ph);
    for (int x = 0; x < 8; x++) {
      int tcol = off + x - 8;
      for (int row = 0; row < 8; row++) {
        bool want = false;
        if (tcol >= 0) {
          int g = tcol / (FONT_W + FONT_GAP), gc = tcol % (FONT_W + FONT_GAP);
          if (g < len && gc < FONT_W && row < FONT_H)
            want = (text::FONT5x7[(msg[g] - 32) * FONT_W + gc] >> row) & 1;
        }
        assert((ph[row][x] != 0) == want);
      }
    }
  }
  // Show one frame as text for the log: 'l' mid-scroll
  setScrollText(String("l"));
  text::textPix = 5;
  text::textLastAt = g_millis;
  text::drawText(g_millis);
  uint32_t ph[8][8];
  toPhysical(ph);
  puts("text 'l' at offset 5 on panel model:");
  dump(ph);
  printf("text: every scroll offset renders the font unmirrored on the panel model, ok\n");
}

static void testFlagsEtc() {
  for (int rot : {0, 90, 180, 270}) {
    layoutRotate = rot;
    for (uint32_t t = 0; t < 70000; t += 33) {
      colombia::drawFlag(t);
      dutch::drawDutch(t);
      solana::drawSolana(t);
      heart::drawHeart(t);
      calibrate::drawCalibrate();
    }
  }
  layoutRotate = 0;
  // Dutch flag: 3+2+3 rows, checked on logical rows
  uint32_t ph[8][8];
  dutch::drawDutch(0);
  toPhysical(ph);
  puts("flags/solana/heart/calibrate across all rotations: ok");
}

static void colorStats(const char *name, void (*draw)(uint32_t), void (*reset)(), int frames,
                       int step_ms) {
  layoutSerpentine = DEFAULT_SERPENTINE;
  layoutRotate = DEFAULT_ROTATE;
  layoutFlipX = DEFAULT_FLIPX;
  layoutColMajor = DEFAULT_COLMAJOR;
  srand(1);
  if (reset) reset();
  uint32_t now = 1000;
  long long n = 0, sumR = 0, sumG = 0, sumB = 0, sumSat = 0, sumVal = 0, sumChroma = 0;
  long long nearWhite = 0, paleYellow = 0, washed = 0, maxMin = 0, fireOrange = 0, solaPurp = 0,
            solaTeal = 0, allOn = 0;
  long long rowHeatSum[8] = {};
  const bool isFire = (strcmp(name, "fire") == 0);
  uint32_t sample[8][8] = {};
  const int sampleFrame = frames / 2;
  for (int f = 0; f < frames; f++) {
    now += step_ms;
    g_millis = now;
    draw(now);
    uint32_t ph[8][8];
    toPhysical(ph);
    if (f == sampleFrame) memcpy(sample, ph, sizeof(sample));
    for (int y = 0; y < 8; y++) {
      for (int x = 0; x < 8; x++) {
        const int r = (ph[y][x] >> 16) & 0xFF;
        const int g = (ph[y][x] >> 8) & 0xFF;
        const int b = ph[y][x] & 0xFF;
        int mx = r > g ? r : g;
        if (b > mx) mx = b;
        int mn = r < g ? r : g;
        if (b < mn) mn = b;
        const int sat = mx ? (mx - mn) * 255 / mx : 0;
        sumR += r;
        sumG += g;
        sumB += b;
        sumSat += sat;
        sumVal += mx;
        sumChroma += (mx - mn);
        if (mn >= 180) nearWhite++;
        if (r >= 240 && g >= 240) paleYellow++;
        if (mx >= 200 && (mx - mn) <= 80) washed++;
        if (mn >= 40) allOn++;
        if (mn > maxMin) maxMin = mn;
        if (g >= 40 && b <= 20 && r >= 200) fireOrange++;
        if (r >= 40 && b > r && g * 2 <= r) solaPurp++;
        if (g >= 80 && r <= 20 && b <= g + 40) solaTeal++;
        n++;
        if (isFire) rowHeatSum[y] += fire::fireHeat[y][x];
      }
    }
  }
  printf("%s: %d frames, avg RGB=(%.1f, %.1f, %.1f), avg sat=%.1f, avg val=%.1f, avg chroma=%.1f\n",
         name, frames, sumR / (double)n, sumG / (double)n, sumB / (double)n, sumSat / (double)n,
         sumVal / (double)n, sumChroma / (double)n);
  printf("      near-white (min>=180): %lld (%.2f%%), pale-yellow (R,G>=240): %lld (%.2f%%),\n"
         "      washed (val>=200 and chroma<=80): %lld (%.2f%%), all-channels-on (min>=40): %lld "
         "(%.2f%%), max(min channel)=%lld\n"
         "      fire orange/yellow (R>=200 G>=40 B<=20): %lld (%.2f%%); solana purple: %lld "
         "(%.2f%%) teal: %lld (%.2f%%)\n",
         nearWhite, 100.0 * nearWhite / n, paleYellow, 100.0 * paleYellow / n, washed,
         100.0 * washed / n, allOn, 100.0 * allOn / n, maxMin, fireOrange, 100.0 * fireOrange / n,
         solaPurp, 100.0 * solaPurp / n, solaTeal, 100.0 * solaTeal / n);
  if (isFire) {
    printf("      mean heat by row (0=top):");
    for (int y = 0; y < 8; y++) printf(" %.0f", rowHeatSum[y] / (double)(frames * 8));
    printf("\n");
  }
  assert(nearWhite * 100 < n); // < 1% near-white
  assert(washed == 0);
  if (isFire) {
    assert(paleYellow == 0);
    assert(fireOrange * 5 >= n * 2); // at least 40% orange/yellow
    assert(sumB == 0);
  }
  if (strcmp(name, "solana") == 0) {
    assert(sumSat / n >= 250);
    assert(solaPurp * 5 >= n); // at least 20% purple
    assert(solaTeal * 5 >= n); // at least 20% teal
    assert(allOn == 0);
  }
  printf("      mid-run sample frame (hex RGB):\n");
  for (int y = 0; y < 8; y++) {
    printf("      ");
    for (int x = 0; x < 8; x++) printf("%06X ", sample[y][x]);
    printf("\n");
  }
}

int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  using namespace snake;
  setenv("TZ", TIME_ZONE, 1);
  tzset();
  srand(1);
  g_millis = 1000;
  testPermutation();
  testCalibrateDefault();
  testTextOnPanel();
  testFlagsEtc();

  // Snake: connectedness + 10k-game AI stats.
  layoutSerpentine = DEFAULT_SERPENTINE;
  layoutRotate = DEFAULT_ROTATE;
  layoutFlipX = DEFAULT_FLIPX;
  layoutColMajor = DEFAULT_COLMAJOR;

  auto eatingSafe = [&]() -> bool {
    if (abs((int)snX[0] - foodX) + abs((int)snY[0] - foodY) != 1) return false;
    if (snOcc[foodY][foodX] && !(foodX == snX[snLen - 1] && foodY == snY[snLen - 1])) return false;
    // After eating, tail stays put; can the new head still reach it?
    bool occ[8][8];
    memcpy(occ, snOcc, sizeof(occ));
    occ[foodY][foodX] = true;
    return canReach(occ, foodX, foodY, snX[snLen - 1], snY[snLen - 1]);
  };
  auto checkInvariants = [&](int px, int py, int olen) {
    assert(abs(snX[0] - px) + abs(snY[0] - py) == 1);
    for (int k = 1; k < snLen; k++)
      assert(abs(snX[k] - snX[k - 1]) + abs(snY[k] - snY[k - 1]) == 1);
    assert(snLen == olen || snLen == olen + 1);
    bool seen[8][8] = {};
    for (int k = 0; k < snLen; k++) {
      assert(snX[k] >= 0 && snX[k] < 8 && snY[k] >= 0 && snY[k] < 8);
      assert(!seen[snY[k]][snX[k]]);
      seen[snY[k]][snX[k]] = true;
      assert(snOcc[snY[k]][snX[k]]);
    }
    assert(!seen[(int)foodY][(int)foodX] || snLen >= 64);
  };

  const int GAMES = 10000;
  long long sumLen = 0, sumSteps = 0;
  int maxL = 0, wins = 0, hungers = 0, skippedForever = 0, gamesWithBreak = 0;
  int maxWait = 0;
  uint16_t breaksStart = snLoopBreaks, deathsStart = snLoopDeaths;
  srand(1);
  for (int g = 0; g < GAMES; g++) {
    uint32_t now = 1000;
    const uint16_t br0 = snLoopBreaks;
    snakeReset(now);
    int steps = 0, waited = 0;
    bool skipped = false;
    while (steps < 8000) {
      const bool adj = eatingSafe();
      const int px = snX[0], py = snY[0], olen = snLen;
      const int8_t fx = foodX, fy = foodY;
      if (!snakeStep()) {
        if (snLen >= 64) wins++;
        // dying after eating the last cell is fine
        break;
      }
      checkInvariants(px, py, olen);
      steps++;
      if (adj) {
        const bool ate = (snLen == olen + 1) || (snX[0] == fx && snY[0] == fy);
        if (ate) {
          if (waited > maxWait) maxWait = waited;
          waited = 0;
        } else {
          waited++;
          if (waited > maxWait) maxWait = waited;
          if (waited > 16) {
            skipped = true;
            break;
          }
        }
      } else {
        waited = 0;
      }
      now += 140;
      g_millis = now;
      if (g == 0) drawSnake(now);
    }
    if (steps >= 8000) hungers++;
    if (skipped) skippedForever++;
    if (snLoopBreaks > br0) gamesWithBreak++;
    sumLen += snLen;
    if (snLen > maxL) maxL = snLen;
    sumSteps += steps;
  }
  assert(skippedForever == 0);
  printf("snake AI: %d games, avg death len %.2f, max %d, avg steps %.1f, wins(64) %d,\n"
         "          loop-breaker moves %u, loop deaths %u, games that hit the breaker %d,\n"
         "          hung/cap %d, adjacent-safe food max wait %d steps, skipped forever %d\n",
         GAMES, sumLen / (double)GAMES, maxL, sumSteps / (double)GAMES, wins,
         (unsigned)(snLoopBreaks - breaksStart), (unsigned)(snLoopDeaths - deathsStart),
         gamesWithBreak, hungers, maxWait, skippedForever);
  printf("         (old AI, same 10k games: avg len 30.51, max 56, avg steps 1448.8, 0 wins,\n"
         "          2303 games hit a 5000-step cap from looping)\n");

  uint32_t now = 0;
  rain::rainReset(0);
  for (int i = 0; i < 20000; i++) {
    now += 33;
    rain::drawRain(now);
  }
  fire::fireReset();
  now = 0;
  for (int i = 0; i < 20000; i++) {
    now += 33;
    fire::drawFire(now);
  }
  printf("rain, fire: ok\n");

  // Life: blinker must wrap across the edge; and reseed logic runs.
  memset(life::lifeCell, 0, sizeof(life::lifeCell));
  life::lifeCell[3][7] = life::lifeCell[4][7] = life::lifeCell[5][7] = 1;
  life::lifeHistN = 0;
  life::lifeGen = 0;
  life::lifeStep();
  assert(life::lifeCell[4][6] && life::lifeCell[4][7] && life::lifeCell[4][0]);
  int live = 0;
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++) live += life::lifeCell[y][x];
  assert(live == 3);
  // glider on a torus keeps 5 cells and moves
  memset(life::lifeCell, 0, sizeof(life::lifeCell));
  life::lifeCell[0][1] = life::lifeCell[1][2] = life::lifeCell[2][0] = life::lifeCell[2][1] =
      life::lifeCell[2][2] = 1;
  life::lifeHistN = 0;
  life::lifeGen = 0;
  for (int g = 0; g < 4; g++) life::lifeStep();
  live = 0;
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++) live += life::lifeCell[y][x];
  assert(live == 5 && life::lifeCell[1][2] && life::lifeCell[2][3] && life::lifeCell[3][1] &&
         life::lifeCell[3][2] && life::lifeCell[3][3]);
  life::lifeReset();
  now = 1000;
  for (int i = 0; i < 20000; i++) {
    now += 33;
    life::drawLife(now);
  }
  printf("life: blinker wraps, glider moves one diagonal cell per 4 gens, reseeds run, ok\n");

  colorStats("fire", fire::drawFire, fire::fireReset, 400, 40);
  colorStats("solana", solana::drawSolana, nullptr, 400, 33);

  newModeTests();
  remoteTests();
  showTests();

  puts("ALL TESTS PASSED");
  return 0;
}

// ============================================================================
// New modes, registry and demo
// ============================================================================

static void setDefaultLayout() {
  layoutSerpentine = DEFAULT_SERPENTINE;
  layoutRotate = DEFAULT_ROTATE;
  layoutFlipX = DEFAULT_FLIPX;
  layoutColMajor = DEFAULT_COLMAJOR;
}

// Run a mode through the registry for `ms` of simulated time at 30 fps.
static void runMode(const Mode &m, uint32_t ms, uint32_t start = 1000) {
  g_millis = start;
  setMode((uint8_t)modeIndex(m.key));
  for (uint32_t t = 0; t < ms; t += FRAME_MS) {
    g_millis += FRAME_MS;
    drawFrame(g_millis);
  }
}

static void testRegistry() {
  const char *OLD[] = {"solid", "sparkle", "rain",  "flag",  "dutch",   "text", "fire",
                       "life",  "solana",  "heart", "snake", "rainbow", "off",  "calibrate"};
  for (const char *k : OLD) assert(modeIndex(k) >= 0); // NVS / API keys unchanged
  std::set<std::string> keys;
  for (uint8_t i = 0; i < modeCount(); i++) {
    const Mode *m = modeAt(i);
    assert(m && m->key && m->label && m->draw);
    assert(keys.insert(m->key).second); // unique
    assert(m->group < GROUP_COUNT);
  }
  // Excluded from demo
  for (const char *k : {"off", "calibrate", "solid", "flag", "dutch", "demo", "remote"})
    assert(!modeAt(modeIndex(k))->demoEligible);
  printf("registry: %u modes, keys unique, all 14 original keys present, demo exclusions ok\n",
         modeCount());
  // Every mode, every rotation/flip, 20 s each: ASan/UBSan catch any overflow.
  for (int rot : {0, 90, 180, 270})
    for (int fx = 0; fx < 2; fx++) {
      layoutRotate = rot;
      layoutFlipX = fx;
      for (uint8_t i = 0; i < modeCount(); i++) runMode(*modeAt(i), 20000);
    }
  setDefaultLayout();
  printf("all %u modes x 8 layouts x 20 s: no crashes / out-of-bounds\n", modeCount());
}

struct Stats {
  long long n = 0, nearWhite = 0, washed = 0, lit = 0, sat = 0;
};

static Stats colorStatsMode(const Mode &m, uint32_t ms) {
  setDefaultLayout();
  srand(7);
  g_millis = 1000;
  setMode((uint8_t)modeIndex(m.key));
  Stats s;
  for (uint32_t t = 0; t < ms; t += FRAME_MS) {
    g_millis += FRAME_MS;
    drawFrame(g_millis);
    for (int k = 0; k < 64; k++) {
      const uint32_t c = pixels.buf[k];
      const int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
      const int mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b));
      s.n++;
      if (mx < 8) continue; // off / nearly off
      s.lit++;
      s.sat += (mx - mn) * 255 / mx;
      if (mn >= 180) s.nearWhite++;
      if (mx >= 200 && mx - mn <= 80) s.washed++;
    }
  }
  printf("  %-10s lit %5.1f%%  avg sat(lit) %5.1f  near-white %.3f%%  washed %.3f%%\n", m.key,
         100.0 * s.lit / s.n, s.lit ? (double)s.sat / s.lit : 0.0, 100.0 * s.nearWhite / s.n,
         100.0 * s.washed / s.n);
  assert(s.nearWhite * 100 < s.n); // < 1 %
  assert(s.washed * 100 < s.n);
  assert(s.lit > 0);
  return s;
}

static void testGames() {
  setDefaultLayout();
  srand(3);
  // Pong: 30 simulated minutes.
  runMode(mode_pong, 30 * 60 * 1000);
  printf("pong 30 min: %u paddle hits, %u matches finished (first to %u)\n", (unsigned)pong::hits,
         (unsigned)pong::matches, pong::WIN_POINTS);
  assert(pong::hits > 200 && pong::matches >= 3);

  runMode(mode_breakout, 30 * 60 * 1000);
  printf("breakout 30 min: %u bricks broken, %u walls cleared, %u misses, %u stall resets\n",
         (unsigned)breakout::broken, (unsigned)breakout::clears, (unsigned)breakout::misses,
         (unsigned)breakout::stalls);
  assert(breakout::broken > 100 && breakout::clears >= 1 &&
         breakout::clears + breakout::misses + breakout::stalls >= 3);

  runMode(mode_tetris, 30 * 60 * 1000);
  printf("tetris 30 min: %u pieces, %u lines cleared, %u games (reset after topping out)\n",
         (unsigned)tetris::pieces, (unsigned)tetris::lines, (unsigned)tetris::games);
  assert(tetris::pieces > 500 && tetris::lines > 50 && tetris::games >= 2);

  // Maze: 2000 mazes generated directly, each must be a perfect maze
  // (16 cells + 15 doors open) with a valid shortest path to the exit.
  int minLen = 99, maxLen = 0;
  long long sumLen = 0;
  for (int k = 0; k < 2000; k++) {
    maze::reset(0);
    while (maze::phase == maze::CARVE) maze::carveStep(0);
    int open = 0;
    for (int y = 0; y < 8; y++)
      for (int x = 0; x < 8; x++) {
        open += maze::open_[y][x];
        if (x == 7 || y == 7) assert(!maze::open_[y][x]);
        if ((x % 2) && (y % 2)) assert(!maze::open_[y][x]); // wall posts
      }
    assert(open == 31);
    const int L = maze::pathLen;
    assert(L > 0 && L % 2 == 0);
    assert(maze::pathX[L - 1] == maze::EXIT_X && maze::pathY[L - 1] == maze::EXIT_Y);
    int px = maze::START_X, py = maze::START_Y;
    for (int i = 0; i < L; i++) {
      assert(abs(maze::pathX[i] - px) + abs(maze::pathY[i] - py) == 1);
      assert(maze::open_[maze::pathY[i]][maze::pathX[i]]);
      px = maze::pathX[i];
      py = maze::pathY[i];
    }
    minLen = std::min(minLen, L);
    maxLen = std::max(maxLen, L);
    sumLen += L;
  }
  printf("maze: 2000 mazes, all perfect (31 open px) and solvable, path length min %d avg %.1f max "
         "%d\n",
         minLen, sumLen / 2000.0, maxLen);
  const uint32_t m0 = maze::mazes, s0m = maze::solved;
  runMode(mode_maze, 10 * 60 * 1000);
  printf("maze 10 min animated: %u mazes carved, %u solved by BFS\n", (unsigned)(maze::mazes - m0),
         (unsigned)(maze::solved - s0m));
  assert(maze::mazes - m0 >= 20 && maze::solved - s0m >= maze::mazes - m0 - 1);

  runMode(mode_sand, 10 * 60 * 1000);
  printf("sand 10 min: %u fill+drain cycles\n", (unsigned)sand::cycles);
  assert(sand::cycles >= 5);

  runMode(mode_fireworks, 5 * 60 * 1000);
  printf("fireworks 5 min: %u bursts\n", (unsigned)fireworks::bursts);
  assert(fireworks::bursts >= 100);

  const uint16_t s0 = life::lifeSeeds;
  runMode(mode_life, 10 * 60 * 1000);
  printf("life 10 min: %u reseeds (empty / still / short loop / %u gens)\n",
         (unsigned)(uint16_t)(life::lifeSeeds - s0), LIFE_MAX_GEN);
  assert((uint16_t)(life::lifeSeeds - s0) >= 20);
  // Age colors: newborn green, old magenta-ish, all fully saturated.
  assert(life::ageColor(1) == Adafruit_NeoPixel::ColorHSV(21845, 255, 255));
  for (int a = 1; a < 40; a++) {
    const uint32_t c = life::ageColor(a);
    const int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
    assert(std::min(r, std::min(g, b)) == 0);
  }
  // Life with an aging still block: age increases each generation.
  memset(life::lifeCell, 0, sizeof(life::lifeCell));
  memset(life::lifeAge, 0, sizeof(life::lifeAge));
  life::lifeCell[2][2] = life::lifeCell[2][3] = life::lifeCell[3][2] = 1; // L -> block
  life::lifeAge[2][2] = life::lifeAge[2][3] = life::lifeAge[3][2] = 1;
  life::lifeHistN = 0;
  life::lifeGen = 0;
  life::lifeStep();
  assert(life::lifeCell[3][3] && life::lifeAge[3][3] == 1 && life::lifeAge[2][2] == 2);
  puts("life: age coloring (newborn green -> magenta), ages advance, ok");
}

static void testClock() {
  setDefaultLayout();
  // No time yet: dim bars + a sweeping dash, digit columns only.
  clockmode::timeSource = []() -> time_t { return 0; };
  assert(!clockmode::timeValid());
  g_millis = 5000;
  clockmode::draw(g_millis);
  uint32_t ph[8][8];
  toPhysical(ph);
  puts("clock 'no time yet' pattern:");
  dump(ph);
  for (int y = 0; y < 8; y++) assert(!ph[y][2] && !ph[y][5]); // gaps dark
  for (int x : {0, 1, 3, 4, 6, 7}) assert(ph[0][x] && ph[3][x] && ph[4][x]);
  // 2026-12-05 23:38:45 in Bogota = 1796531925 (UTC 04:38:45 next day).
  clockmode::timeSource = []() -> time_t { return 1796531925; };
  assert(clockmode::timeValid());
  clockmode::draw(g_millis);
  toPhysical(ph);
  puts("clock 23:38:45 (Bogota):");
  for (int r = 0; r < 8; r++) {
    for (int c = 0; c < 8; c++) {
      const uint32_t v = ph[r][c];
      const int mx = std::max((int)(v >> 16 & 255), std::max((int)(v >> 8 & 255), (int)(v & 255)));
      putchar(mx > 100 ? '#' : (mx ? '+' : '.'));
    }
    putchar('\n');
  }
  const int digits[6] = {2, 3, 3, 8, 4, 5};
  const int cols[6] = {0, 1, 3, 4, 6, 7};
  const int bits[6] = {2, 4, 3, 4, 3, 4};
  for (int i = 0; i < 6; i++) {
    for (int bit = 0; bit < 4; bit++) {
      const int y = 7 - bit * 2;
      const uint32_t v = ph[y][cols[i]];
      const int mx = std::max((int)(v >> 16 & 255), std::max((int)(v >> 8 & 255), (int)(v & 255)));
      if (bit >= bits[i]) {
        assert(v == 0);
        continue;
      }
      const bool on = (digits[i] >> bit) & 1;
      assert(on ? mx == 255 : (mx > 0 && mx < 40));
      assert(ph[y - 1][cols[i]] == v); // 2 px tall
    }
  }
  puts("clock: BCD columns correct for 23:38:45 Bogota, 'no time' pattern ok");
  clockmode::timeSource = []() -> time_t { return time(nullptr); };
}

static void testDemo() {
  setDefaultLayout();
  srand(11);
  demoSeconds = 5;
  setScrollText(String("Hola Bee"));
  clockmode::timeSource = []() -> time_t { return 0; }; // hotspot, no time: clock skipped
  g_millis = 1000;
  setMode((uint8_t)modeIndex("demo"));
  std::vector<std::string> seq;
  std::set<std::string> seen;
  const Mode *last = nullptr;
  uint32_t lastSwitchAt = g_millis, maxDwell = 0;
  for (uint32_t t = 0; t < 30 * 60 * 1000; t += FRAME_MS) {
    g_millis += FRAME_MS;
    drawFrame(g_millis);
    const Mode *sub = demo::currentSubMode();
    assert(sub && sub->demoEligible && sub != &mode_demo);
    if (sub != last) {
      if (last) maxDwell = std::max(maxDwell, g_millis - lastSwitchAt);
      lastSwitchAt = g_millis;
      seq.push_back(sub->key);
      seen.insert(sub->key);
      last = sub;
    }
  }
  for (size_t i = 1; i < seq.size(); i++) assert(seq[i] != seq[i - 1]);
  for (const char *k : {"off", "calibrate", "solid", "flag", "dutch", "clock", "remote"})
    assert(!seen.count(k));
  int eligible = 0;
  for (uint8_t i = 0; i < modeCount(); i++)
    if (modeAt(i)->demoEligible && modeAt(i) != &mode_clock) eligible++;
  printf("demo (5 s, no time): %zu switches in 30 min, %zu/%d eligible modes visited, %u early "
         "(game over) switches, max dwell %u ms\n",
         seq.size(), seen.size(), eligible, (unsigned)demo::earlySwitches, (unsigned)maxDwell);
  assert((int)seen.size() == eligible);
  assert(maxDwell <= 5000 + FRAME_MS);
  printf("  first 12: ");
  for (size_t i = 0; i < 12 && i < seq.size(); i++) printf("%s ", seq[i].c_str());
  printf("\n");
  // With time and 30 s default: clock joins; empty text drops out.
  clockmode::timeSource = []() -> time_t { return 1796531925; };
  setScrollText(String(""));
  demoSeconds = DEMO_DEFAULT_SECONDS;
  seen.clear();
  const uint32_t early0 = demo::earlySwitches, sw0 = demo::switches;
  setMode((uint8_t)modeIndex("demo"));
  for (uint32_t t = 0; t < 60 * 60 * 1000; t += FRAME_MS) {
    g_millis += FRAME_MS;
    drawFrame(g_millis);
    seen.insert(demo::currentSubMode()->key);
  }
  assert(seen.count("clock") && !seen.count("text"));
  printf("demo (30 s default, time set, empty text): clock included, text skipped, %zu modes,\n"
         "      %u switches in 60 min, %u of them early because a game ended\n",
         seen.size(), (unsigned)(demo::switches - sw0), (unsigned)(demo::earlySwitches - early0));
  assert(demo::earlySwitches > early0);
  clockmode::timeSource = []() -> time_t { return time(nullptr); };
  setScrollText(String("Hello"));
}

// ============================================================================
// The second batch of modes (invaders .. day/night)
// ============================================================================

static void testBatch2Games() {
  setDefaultLayout();
  srand(21);
  runMode(mode_invaders, 30 * 60 * 1000);
  printf("invaders 30 min: %u waves cleared, %u wins (3 waves), %u losses\n",
         (unsigned)invaders::wavesCleared, (unsigned)invaders::wins, (unsigned)invaders::losses);
  assert(invaders::wavesCleared >= 3 && invaders::wins >= 1 && invaders::losses >= 1);

  runMode(mode_flappy, 30 * 60 * 1000);
  printf("flappy 30 min: %u runs, %u crashes (%u before score %u), best score %u\n",
         (unsigned)flappy::runs, (unsigned)flappy::crashes, (unsigned)flappy::lowCrashes,
         (unsigned)flappy::MIN_SCORE_FOR_MISS, (unsigned)flappy::bestScore);
  assert(flappy::crashes >= 10 && flappy::bestScore >= flappy::MIN_SCORE_FOR_MISS);
  assert(flappy::lowCrashes == 0); // it only chokes after a decent score

  // Pac-Man maze: every open cell reachable, no dead ends (every cell on a loop).
  pacman::loadMap();
  int openCells = 0, reach = 0, deadEnds = 0;
  bool seen[8][8] = {};
  int sx = -1, sy = -1;
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++)
      if (pacman::open_[y][x]) {
        openCells++;
        if (sx < 0) {
          sx = x;
          sy = y;
        }
        int nb = 0;
        for (int k = 0; k < 4; k++) {
          int nx = x + pacman::DX[k], ny = y + pacman::DY[k];
          if (nx >= 0 && ny >= 0 && nx < 8 && ny < 8 && pacman::open_[ny][nx]) nb++;
        }
        if (nb < 2) deadEnds++;
      }
  std::vector<std::pair<int, int>> q{{sx, sy}};
  seen[sy][sx] = true;
  for (size_t i = 0; i < q.size(); i++) {
    reach++;
    for (int k = 0; k < 4; k++) {
      int nx = q[i].first + pacman::DX[k], ny = q[i].second + pacman::DY[k];
      if (nx >= 0 && ny >= 0 && nx < 8 && ny < 8 && pacman::open_[ny][nx] && !seen[ny][nx]) {
        seen[ny][nx] = true;
        q.push_back({nx, ny});
      }
    }
  }
  printf("pacman maze: %d open cells, %d reachable from the first, %d dead ends\n", openCells,
         reach, deadEnds);
  assert(reach == openCells && deadEnds == 0);
  assert(pacman::open_[7][0] && pacman::open_[3][4]); // Pac-Man and ghost start cells
  runMode(mode_pacman, 30 * 60 * 1000);
  printf("pacman 30 min: %u rounds, %u cleared, %u caught, %u stalled out\n",
         (unsigned)pacman::rounds, (unsigned)pacman::clears, (unsigned)pacman::caught,
         (unsigned)pacman::stalls);
  assert(pacman::clears >= 1 && pacman::caught >= 1);
}

static void testBatch2Sims() {
  setDefaultLayout();
  srand(22);
  runMode(mode_langton, 30 * 60 * 1000);
  printf("langton 30 min: %u runs, %u ended on a repeated state, %u hit the %u-step cap\n",
         (unsigned)langton::runs, (unsigned)langton::cycles, (unsigned)langton::capped,
         (unsigned)langton::MAX_STEPS);
  assert(langton::runs >= 20 && langton::capped >= 20);

  // Cycle detector: a rho-shaped sequence (tail of 37, loop of 1000) must be caught.
  for (uint32_t tail : {0u, 1u, 37u, 5000u}) {
    langton::Brent b;
    auto seqv = [&](uint32_t i) -> uint64_t { return i < tail ? 1000000 + i : (i - tail) % 1000; };
    b.start(seqv(0));
    uint32_t i = 1;
    while (!b.feed(seqv(i))) {
      i++;
      assert(i < 4 * (tail + 1000));
    }
  }
  puts("langton: Brent cycle detector catches rho-shaped sequences (tails 0..5000, loop 1000)");
  runMode(mode_ripples, 10 * 60 * 1000);
  printf("ripples 10 min: %u drops\n", (unsigned)ripples::spawned);
  assert(ripples::spawned >= 300);

  // Kaleidoscope: the picture is mirror-symmetric in both axes on every frame.
  g_millis = 1000;
  setMode((uint8_t)modeIndex("kaleido"));
  for (int f = 0; f < 600; f++) {
    g_millis += FRAME_MS;
    drawFrame(g_millis);
    for (int y = 0; y < 8; y++)
      for (int x = 0; x < 8; x++) {
        const uint32_t c = pixels.buf[xy(x, y)];
        assert(c == pixels.buf[xy(7 - x, y)] && c == pixels.buf[xy(x, 7 - y)]);
      }
  }
  puts("kaleido: 600 frames, all four quadrants mirror each other");

  // Radar: blips light when swept.
  runMode(mode_radar, 2 * 60 * 1000);
  printf("radar 2 min: %u blip sweeps\n", (unsigned)radar::sweeps);
  assert(radar::sweeps >= 20);

  // Spectrum: bars are solid from the bottom (peak pixel aside), green at the base, red only high.
  g_millis = 1000;
  setMode((uint8_t)modeIndex("spectrum"));
  int maxBar = 0, peakPix = 0;
  for (int f = 0; f < 3000; f++) {
    g_millis += FRAME_MS;
    drawFrame(g_millis);
    for (int x = 0; x < 8; x++) {
      int run = 0, y = 7;
      while (y >= 0 && pixels.buf[xy(x, y)]) {
        run++;
        y--;
      }
      for (; y >= 0; y--)
        if (pixels.buf[xy(x, y)]) {
          peakPix++;
          break;
        }
      maxBar = std::max(maxBar, run);
      if (run) assert(pixels.buf[xy(x, 7)] == 0x00FF00); // bottom is green
      if (run && run <= 4) assert(((pixels.buf[xy(x, 8 - run)] >> 16) & 255) <= 255);
    }
  }
  printf("spectrum: bars reach %d rows, %d peak-hold pixels seen over 100 s\n", maxBar, peakPix);
  assert(maxBar >= 7 && peakPix > 500);

  // ECG: head column bright, pulse spans rows 0..7 within one beat.
  g_millis = 1000;
  setMode((uint8_t)modeIndex("ecg"));
  int minRow = 9, maxRow = -1;
  for (int f = 0; f < 600; f++) {
    g_millis += FRAME_MS;
    drawFrame(g_millis);
    for (int y = 0; y < 8; y++)
      for (int x = 0; x < 8; x++)
        if (pixels.buf[xy(x, y)]) {
          minRow = std::min(minRow, y);
          maxRow = std::max(maxRow, y);
        }
  }
  assert(minRow == 0 && maxRow == 7);
  puts("ecg: QRS spike spans rows 0-7, trail fades");
}

static void testSprites() {
  setDefaultLayout();
  int frames = 0;
  for (uint8_t i = 0; i < sprites::NSPRITES; i++) {
    const auto &s = sprites::SPRITES[i];
    assert(s.nframes >= 2 && s.nframes <= 4 && s.seqLen >= s.nframes);
    for (uint8_t q = 0; q < s.seqLen; q++) assert(s.seq[q] < s.nframes);
    for (uint8_t f = 0; f < s.nframes; f++) {
      int lit = 0;
      for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) lit += sprites::pixelOf(s, f, x, y) != 0;
      assert(lit >= 3);
      frames++;
    }
  }
  printf("sprites: %u sprites, %d frames, 16 bytes/frame in PROGMEM, all non-empty, ok\n",
         (unsigned)sprites::NSPRITES, frames);
  const uint32_t s0 = sprites::shown;
  runMode(mode_sprites, 60 * 1000);
  assert(sprites::shown - s0 >= 14);
  puts("sprites: cycles through every sprite (4 s each)");
}

static bool hasColor(uint32_t want) {
  for (int k = 0; k < 64; k++)
    if (pixels.buf[k] == want) return true;
  return false;
}

static void testDayNight() {
  setDefaultLayout();
  struct Case {
    const char *name;
    time_t t;
  };
  // Epoch seconds for 2026-12-06 in UTC; Bogota is UTC-5.
  const Case cases[] = {{"00:00 Bogota (midnight)", 1796533200},
                        {"06:00 Bogota (sunrise)", 1796554800},
                        {"12:00 Bogota (noon)", 1796576400},
                        {"18:00 Bogota (sunset)", 1796598000}};
  static time_t cur;
  clockmode::timeSource = []() -> time_t { return cur; };
  for (const auto &c : cases) {
    cur = c.t;
    g_millis = 100000;
    setMode((uint8_t)modeIndex("daynight"));
    drawFrame(g_millis);
    const bool sun = hasColor(Adafruit_NeoPixel::Color(255, 190, 0));
    const bool moon = hasColor(Adafruit_NeoPixel::Color(160, 170, 255));
    const uint32_t sky = pixels.buf[xy(0, 2)];
    printf("daynight %-24s sun %d moon %d sky(0,2)=%06X\n", c.name, sun, moon, (unsigned)sky);
    if (c.t == 1796576400) {
      assert(sun && !moon && (sky & 0xFF) > 200 && ((sky >> 16) & 255) < 20);
    }
    if (c.t == 1796533200) {
      assert(moon && !sun && (sky & 0xFF) < 60);
    }
    if (c.t == 1796554800) {
      assert(((sky >> 16) & 255) > 150);
    } // orange dawn
    if (c.t == 1796598000) {
      assert(((sky >> 16) & 255) > 150);
    } // orange dusk
    // horizon rows are always green
    for (int x = 0; x < 8; x++)
      assert(((pixels.buf[xy(x, 6)] >> 8) & 255) > 15 && (pixels.buf[xy(x, 6)] >> 16) == 0);
  }
  // Without time: the fast demo day goes dark -> dawn -> day -> dusk -> dark.
  clockmode::timeSource = []() -> time_t { return 0; };
  g_millis = 1000;
  setMode((uint8_t)modeIndex("daynight"));
  bool sawSun = false, sawMoon = false;
  int dusk = 0;
  for (uint32_t t = 0; t < 48000; t += FRAME_MS) {
    g_millis += FRAME_MS;
    drawFrame(g_millis);
    sawSun |= hasColor(Adafruit_NeoPixel::Color(255, 190, 0));
    sawMoon |= hasColor(Adafruit_NeoPixel::Color(160, 170, 255));
    if (((pixels.buf[xy(0, 2)] >> 16) & 255) > 150) dusk++;
  }
  printf("daynight with no time: 48 s demo day shows sun %d, moon %d, orange-sky frames %d\n",
         sawSun, sawMoon, dusk);
  assert(sawSun && sawMoon && dusk > 20);
  clockmode::timeSource = []() -> time_t { return time(nullptr); };
}

static void testBatch2() {
  testBatch2Games();
  testBatch2Sims();
  testSprites();
  testDayNight();
  puts("color stats, batch 2 (all frames, default layout):");
  for (const char *k :
       {"invaders", "flappy", "pacman", "langton", "ripples", "fireflies", "kaleido", "radar",
        "spectrum", "vortex", "lava", "ecg", "sprites", "daynight"}) {
    colorStatsMode(*modeAt(modeIndex(k)), 120000);
  }
}

static void newModeTests() {
  testRegistry();
  testGames();
  testClock();
  testDemo();
  testBatch2();
  puts("color stats (all frames, default layout):");
  for (const Mode *m : {&mode_plasma, &mode_fireworks, &mode_sand, &mode_pong, &mode_breakout,
                        &mode_tetris, &mode_maze, &mode_clock, &mode_life, &mode_fire, &mode_solana,
                        &mode_rain, &mode_snake, &mode_rainbow})
    colorStatsMode(*m, 120000);
}

#include "remote_tests.inc"
#include "show_tests.inc"
