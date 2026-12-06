// Show mode: a scripted, frame-exact, repeatable light show for recording.
//
//   show::start(id)   begin script `id` from t=0 (switches to the show mode)
//   show::stop()      stop; the panel stays dark ("off")
//   mode_show         registry entry (key "show", not in the demo rotation)
//
// Determinism: the show clock is a frame counter (one frame = 33 ms), NOT
// millis(); every step reseeds the shared RNG (src/core/rng.h), resets the
// mode and hands it show-relative time, so a take renders the same frames
// every time. Crossfades (8 frames, ~264 ms) blend the outgoing step's last
// frame into the incoming step (cuts into/out of "off").
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "script.h"

namespace show {

enum State : uint8_t { IDLE, RUNNING, DONE };

struct Status {
  State state;
  uint8_t script; // running / last-started script id
  uint8_t step;   // current step (0-based)
  uint8_t steps;
  const char *label;  // current step label ("" when idle)
  uint32_t elapsedMs; // show clock
  uint32_t totalMs;   // estimate (cap/est per step; actual once a run has finished)
};

void start(uint8_t id); // restart from t=0 even if already running
void stop();            // RUNNING -> DONE (dark); no-op otherwise
void leave();           // registry hook: mode switched away; restore everything
bool busy();            // RUNNING: remote frames/commands are ignored
bool due(uint32_t now); // main loop: true when the next show frame is due
Status status();
uint8_t lastScript();     // last-used script id (BOOT button / default)
uint32_t droppedRemote(); // remote frames/commands refused while a show ran

// Editing (GET/POST /api/show). JSON is validated and stored minified.
bool saveScript(uint8_t id, const char *json, size_t len, char *err, size_t errCap);
void resetScript(uint8_t id); // back to the built-in
bool isCustom(uint8_t id);
// Current script text (custom or built-in) into buf; returns length (0 = too small).
size_t scriptJson(uint8_t id, char *buf, size_t cap);

// Measured run (for /api/show and the sim): per step start and real length in ms.
struct StepRun {
  uint32_t startMs;
  uint32_t durMs;
  uint8_t byEvent; // 1 = ended by its "until" event (+hold), 0 = by time / its cap
};
uint8_t runSteps(); // steps recorded so far
StepRun runStep(uint8_t i);
uint8_t runScript();
State runState();

// The RNG seed a step without its own "seed" gets: f(script seed, step number).
uint32_t deriveSeed(uint32_t scriptSeed, uint32_t stepIndex);

void noteRemoteDrop(); // session.cpp: a remote command/frame was refused

// For tests: the frame about to be / just rendered (global output frame index).
uint32_t frameIndex();

} // namespace show
