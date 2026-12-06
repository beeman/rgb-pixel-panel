// Demo mode: plays every demo-eligible mode (effects, games, simulations,
// rainbow, sparkle, solana, heart, the clock once it has the time, and text
// if there is any) for demoSeconds each (default 30 s, 5-300 s via
// /api/set?demo=N, saved in NVS). Order is shuffled every round and never
// repeats the same mode back to back. A game that ends early (isFinished())
// moves on after DEMO_FINISH_PAUSE_MS.
#include "demo.h"
#include "../modes/registry.h"

namespace demo {

static const uint8_t MAX_MODES = 48;

uint8_t order[MAX_MODES];
uint8_t orderN = 0, orderPos = 0;
int sub = -1; // registry index of the running sub-mode
uint32_t startedAt = 0, finishedAt = 0;
bool finishSeen = false;
uint32_t switches = 0, earlySwitches = 0; // stats for the sim

bool eligible(uint8_t i) {
  const Mode *m = modeAt(i);
  if (!m || !m->demoEligible || m == &mode_demo) return false;
  return !m->demoReady || m->demoReady();
}

void shuffle() {
  orderN = 0;
  for (uint8_t i = 0; i < modeCount() && orderN < MAX_MODES; i++) {
    if (eligible(i)) order[orderN++] = i;
  }
  for (int i = orderN - 1; i > 0; i--) { // Fisher-Yates
    const int j = random(i + 1);
    const uint8_t t = order[i];
    order[i] = order[j];
    order[j] = t;
  }
  if (orderN > 1 && order[0] == sub) { // no back-to-back repeat across rounds
    const uint8_t t = order[0];
    order[0] = order[1];
    order[1] = t;
  }
  orderPos = 0;
}

void next(uint32_t now) {
  for (uint8_t tries = 0; tries < 2 * MAX_MODES; tries++) {
    if (orderPos >= orderN) shuffle();
    if (orderN == 0) break;
    const uint8_t cand = order[orderPos++];
    if (!eligible(cand)) continue; // e.g. the clock lost its time, text was cleared
    sub = cand;
    const Mode *m = modeAt(sub);
    if (m->reset) m->reset(now);
    startedAt = now;
    finishSeen = false;
    switches++;
    Serial.print("Demo: ");
    Serial.println(m->key);
    return;
  }
  sub = modeIndex("rainbow"); // nothing eligible (can't happen with the stock list)
  startedAt = now;
}

void reset(uint32_t now) {
  orderN = 0;
  orderPos = 0;
  sub = -1;
  next(now);
}

void draw(uint32_t now) {
  if (sub < 0) next(now);
  const Mode *m = modeAt(sub);
  bool advance = now - startedAt >= (uint32_t)demoSeconds * 1000UL;
  if (!advance && m->isFinished && (finishSeen || m->isFinished())) {
    if (!finishSeen) {
      finishSeen = true;
      finishedAt = now;
    } else if (now - finishedAt >= DEMO_FINISH_PAUSE_MS) {
      advance = true;
      earlySwitches++;
    }
  }
  if (advance) {
    next(now);
    m = modeAt(sub);
  }
  m->draw(now);
}

const Mode *currentSubMode() {
  return (currentModeIs(mode_demo) && sub >= 0) ? modeAt(sub) : nullptr;
}
} // namespace demo

extern const Mode mode_demo = {"demo",      "Demo",     GROUP_DEMO, false,
                               demo::reset, demo::draw, nullptr,    nullptr};
