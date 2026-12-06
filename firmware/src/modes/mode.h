// Common interface every display mode implements.
//
// Adding a mode = one .cpp file that defines `const Mode mode_<key> = {...};`
// plus one X(<key>) line in MODE_LIST (registry.h). The web page builds its
// buttons from /api/modes, so it picks new modes up automatically.
//
// Rules for a mode:
//  - draw(now) is called every FRAME_MS and must redraw all 64 pixels
//    (showLimited() rescales the buffer in place, so stale frames would dim).
//  - never block: time everything with `now` (millis()).
//  - full-range colors (0-255); global brightness and the current limiter are
//    applied afterwards. Avoid all-three-channels-high colors (read as white).
#pragma once
#include <Arduino.h>
#include "../core/config.h"
#include "../core/display.h"
#include "../core/rng.h" // random(...) -> seedable rng::random_ (see rng.h)
#include "../core/state.h"

enum ModeGroup : uint8_t {
  GROUP_COLORS,
  GROUP_FLAGS,
  GROUP_EFFECTS,
  GROUP_SIMS,
  GROUP_GAMES,
  GROUP_AMBIENT,
  GROUP_CLOCK,
  GROUP_DEMO,
  GROUP_TOOLS,
  GROUP_COUNT
};

struct Mode {
  const char *key;             // API / NVS name, e.g. "snake" (never rename: saved in NVS)
  const char *label;           // button text on the page
  ModeGroup group;             // section on the page
  bool demoEligible;           // demo mode may cycle to it
  void (*reset)(uint32_t now); // on entering the mode (nullptr = nothing to reset)
  void (*draw)(uint32_t now);  // render one frame
  bool (*isFinished)();        // games: true while showing their end state (nullptr = never)
  bool (*demoReady)();         // optional runtime gate for demo (nullptr = always)
};

const char *groupName(ModeGroup g);
