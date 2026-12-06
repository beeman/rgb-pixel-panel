#include "registry.h"
#include "../show/show.h"

#define MODE_PTR(name) &mode_##name,
static const Mode *const MODES[] = {MODE_LIST(MODE_PTR)};
#undef MODE_PTR
static constexpr uint8_t MODE_N = sizeof(MODES) / sizeof(MODES[0]);

static uint8_t current = 0; // setup() selects DEFAULT_MODE_KEY, then NVS
static int previous = -1;

const char *groupName(ModeGroup g) {
  switch (g) {
  case GROUP_COLORS:
    return "Colors";
  case GROUP_FLAGS:
    return "Flags";
  case GROUP_EFFECTS:
    return "Effects";
  case GROUP_SIMS:
    return "Simulations";
  case GROUP_GAMES:
    return "Games";
  case GROUP_AMBIENT:
    return "Ambient";
  case GROUP_CLOCK:
    return "Clock";
  case GROUP_DEMO:
    return "Demo";
  case GROUP_TOOLS:
    return "Tools";
  default:
    return "Other";
  }
}

uint8_t modeCount() {
  return MODE_N;
}

const Mode *modeAt(uint8_t i) {
  return i < MODE_N ? MODES[i] : nullptr;
}

int modeIndex(const char *key) {
  for (uint8_t i = 0; i < MODE_N; i++) {
    if (strcmp(key, MODES[i]->key) == 0) return i;
  }
  return -1;
}

const Mode *currentModePtr() {
  return MODES[current];
}
uint8_t currentModeIndex() {
  return current;
}
int previousModeIndex() {
  return previous;
}
bool currentModeIs(const Mode &m) {
  return MODES[current] == &m;
}

void setCurrentIndexOnly(uint8_t index) {
  if (index < MODE_N) current = index;
}

void setMode(uint8_t index) {
  if (index >= MODE_N) return;
  if (MODES[current] == &mode_show && index != current) show::leave(); // give back palette/text
  if (!(MODES[index] == &mode_show && index == current))
    previous = current; // a show restart keeps the real "before"
  current = index;
  lastFrameAt = 0; // draw the new mode right away
  if (MODES[index]->reset) MODES[index]->reset(millis());
  Serial.print("Mode: ");
  Serial.println(MODES[index]->key);
}

void drawFrame(uint32_t now) {
  clearIntended(); // modes clear with pixels.clear(); keep the shadow in step
  MODES[current]->draw(now);
}
