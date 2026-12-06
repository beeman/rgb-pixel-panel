// Show scripts: a timeline of steps (mode + duration + params), stored as
// compact JSON (built-ins in flash, edited copies in NVS) and parsed into a
// small fixed-size struct when a show starts. No heap kept between runs.
//
// JSON format (every key but "m" and "ms" is optional):
//   {"seed":7,"steps":[
//     {"m":"off","ms":2000},
//     {"m":"text","ms":5000,"text":"Hello friends!","speed":50,"colors":["00e5ff"]},
//     {"m":"breakout","ms":15000,"until":"cleared","hold":900,"turbo":3,"preset":5,"seed":123,"est":6400}
//   ]}
//   m       mode key (not demo/show/remote/calibrate/clock/daynight)
//   ms      step length in ms (300..65000; 100..65000 for "off"); with "until" it is
//           the cap: the step ends at the event (+hold) or at ms, whichever is first
//   text    text mode only: the message (printable ASCII, max 64; default "Hello friends!")
//   speed   text mode only: scroll speed in ms per pixel (10..500)
//   colors  up to 4 "rrggbb": the palette for this step (none = the modes' own colors)
//   until   "cleared" (breakout) | "gameover" (tetris, pong, flappy, pacman, invaders) |
//           "snake-dead" (snake) | "finished" (any game): end when the game ends
//   hold    ms to linger on the end state after the event (0..1500, default 800)
//   turbo   game speed factor 1..8 (frames per output frame; ends at the event)
//   preset  snake: start length, breakout: bricks left, tetris: rows of garbage
//   seed    RNG seed for this step (default: derived from the script seed and step number)
//   est     expected real length in ms of an "until" step (progress display only)
//   label   text shown in the page's progress line (default: the mode label)
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace show {

constexpr uint8_t MAX_STEPS = 40;
constexpr uint16_t MAX_JSON = 3000;  // stored size limit (NVS string max is 4000)
constexpr uint16_t POOL_BYTES = 420; // texts + labels of one script
constexpr uint8_t SCRIPT_COUNT = 2;  // 0 = social, 1 = full
constexpr uint8_t MAX_COLORS_STEP = 4;
constexpr uint16_t FRAME_MS_SHOW = 33; // show clock: one frame = 33 ms (== FRAME_MS)

enum Until : uint8_t { UNTIL_NONE, UNTIL_CLEARED, UNTIL_GAMEOVER, UNTIL_DEAD, UNTIL_FINISHED };

struct Step {
  uint8_t mode;     // registry index
  uint8_t until;    // Until
  uint8_t turboX10; // 10 = 1.0x
  uint8_t preset;   // 0 = none
  uint8_t nColors;
  uint16_t speedMs; // text: ms per pixel (0 = normal)
  uint16_t ms;      // length, or cap when until != NONE
  uint16_t est;     // 0 = unknown
  uint16_t hold;    // ms after the event
  int16_t text;     // offset into Script::pool, -1 = none
  int16_t label;    // ditto
  uint32_t seed;    // 0 = derive
  uint32_t colors[MAX_COLORS_STEP];
};

struct Script {
  uint32_t seed;
  uint8_t n;
  uint16_t poolUsed;
  Step steps[MAX_STEPS];
  char pool[POOL_BYTES];
};

const char *scriptName(uint8_t id);  // "social" / "full"
int scriptId(const char *name);      // -1 if unknown
const char *builtinJson(uint8_t id); // built-in script text (flash)

// Parse + validate. On failure returns false and fills err ("step 3: ...").
bool parse(const char *json, size_t len, Script &out, char *err, size_t errCap);

const char *stepLabel(const Script &s, uint8_t i); // label or the mode's label
const char *stepText(const Script &s, uint8_t i);  // text or nullptr

// Persistence (src/show/store.cpp on the board, an in-memory fake in the sim).
bool storeLoad(uint8_t id, char *buf, size_t cap); // false = no custom script
bool storeSave(uint8_t id, const char *json);
void storeErase(uint8_t id);
uint8_t storeLoadLast();
void storeSaveLast(uint8_t id);

} // namespace show
