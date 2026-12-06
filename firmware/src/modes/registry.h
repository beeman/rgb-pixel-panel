// The list of all modes, the current mode and mode switching.
#pragma once
#include "mode.h"

// One line per mode. Order = order of buttons within each group on the page.
// Keys are saved in NVS and used by the API, so never rename an existing one.
#define MODE_LIST(X)                                                                               \
  X(solid)                                                                                         \
  X(sparkle)                                                                                       \
  X(rain)                                                                                          \
  X(flag)                                                                                          \
  X(dutch)                                                                                         \
  X(text)                                                                                          \
  X(fire)                                                                                          \
  X(life)                                                                                          \
  X(solana)                                                                                        \
  X(heart)                                                                                         \
  X(snake)                                                                                         \
  X(rainbow)                                                                                       \
  X(off)                                                                                           \
  X(calibrate)                                                                                     \
  X(plasma)                                                                                        \
  X(fireworks)                                                                                     \
  X(sand)                                                                                          \
  X(pong)                                                                                          \
  X(breakout)                                                                                      \
  X(tetris)                                                                                        \
  X(maze)                                                                                          \
  X(invaders)                                                                                      \
  X(flappy)                                                                                        \
  X(pacman)                                                                                        \
  X(langton)                                                                                       \
  X(ripples)                                                                                       \
  X(fireflies)                                                                                     \
  X(kaleido)                                                                                       \
  X(radar)                                                                                         \
  X(spectrum)                                                                                      \
  X(vortex)                                                                                        \
  X(lava)                                                                                          \
  X(ecg)                                                                                           \
  X(sprites)                                                                                       \
  X(daynight)                                                                                      \
  X(clock)                                                                                         \
  X(demo)                                                                                          \
  X(remote)                                                                                        \
  X(show)

#define MODE_DECLARE(name) extern const Mode mode_##name;
MODE_LIST(MODE_DECLARE)
#undef MODE_DECLARE

uint8_t modeCount();
const Mode *modeAt(uint8_t i);
int modeIndex(const char *key); // -1 if unknown
const Mode *currentModePtr();
uint8_t currentModeIndex();
int previousModeIndex(); // mode active before the last setMode() (-1 = none)
bool currentModeIs(const Mode &m);

void setMode(uint8_t index);             // reset + switch (prints to Serial)
void setCurrentIndexOnly(uint8_t index); // used by loadPrefs before setup's setMode
void drawFrame(uint32_t now);
