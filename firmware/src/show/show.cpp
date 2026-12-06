#include "show.h"
#include "../core/rng.h"
#include "../core/state.h"
#include "../modes/colors/text.h"
#include "../modes/games/presets.h"
#include "../modes/registry.h"

namespace show {

static const uint32_t V0 = 10000;     // virtual `now` every step starts from
static const uint8_t FADE_FRAMES = 8; // 8 * 33 ms = 264 ms

static Script cur; // the running script
static State st = IDLE;
static uint8_t curId = 0; // running / pending script
static uint8_t last = 0;  // last-used script
static bool lastLoaded = false;
static uint8_t stepIdx = 0;
static uint32_t stepFrame = 0; // frames drawn in this step
static uint32_t frame = 0;     // output frames of the show so far
static uint32_t stepStartFrame = 0;
static int32_t carryMs = 0; // rounding carry for fixed-length steps
static uint32_t capFrames = 0;
static bool finSeen = false;
static uint32_t finFrame = 0;
static uint32_t nextFrameAt = 0;
static uint32_t remoteDrops = 0;
static bool pendingStep =
    false; // the step at stepIdx still has to be started (reset, seed, params)
static bool pendingStart = false; // start() asked for curId (else: the last-used one)
static uint16_t subDone = 0;      // game sub-draws done in this step

static uint8_t snap[NUM_LEDS * 3]; // last frame of the previous step (fade source)
static uint8_t fadeFrames = 0;

// settings the show borrows (restored when it ends)
static uint32_t bkPalette[MAX_COLORS];
static uint8_t bkPaletteCount = 0;
static char bkText[MAX_TEXT + 1];
static bool borrowed = false;

static StepRun run[MAX_STEPS];
static uint8_t runN = 0;
static uint8_t runScriptId = 0;
static State runStateV = IDLE;
static uint16_t measuredDur[SCRIPT_COUNT][MAX_STEPS]; // last finished run per script (0 = none)
static bool haveMeasured[SCRIPT_COUNT];

uint8_t lastScript() {
  if (!lastLoaded) {
    lastLoaded = true;
    const uint8_t l = storeLoadLast();
    last = l < SCRIPT_COUNT ? l : 0;
  }
  return last;
}

uint32_t droppedRemote() {
  return remoteDrops;
}
void noteRemoteDrop() {
  remoteDrops++;
}
bool busy() {
  return st == RUNNING;
}
uint32_t frameIndex() {
  return frame;
}

static void borrow() {
  if (borrowed) return;
  memcpy(bkPalette, palette, sizeof(palette));
  bkPaletteCount = paletteCount;
  memcpy(bkText, scrollText, sizeof(scrollText));
  borrowed = true;
  saveSuspended = true;
}

static void restore() {
  if (borrowed) {
    memcpy(palette, bkPalette, sizeof(palette));
    paletteCount = bkPaletteCount;
    memcpy(scrollText, bkText, sizeof(scrollText));
    borrowed = false;
  }
  setTextSpeed(0);
  saveSuspended = false;
  rng::seedFromEntropy(); // the next normal mode must not replay the show's stream
}

size_t scriptJson(uint8_t id, char *buf, size_t cap) {
  if (id >= SCRIPT_COUNT || cap < 8) return 0;
  if (storeLoad(id, buf, cap)) return strlen(buf);
  const char *b = builtinJson(id);
  const size_t n = strlen(b);
  if (n + 1 > cap) return 0;
  memcpy(buf, b, n + 1);
  return n;
}

bool isCustom(uint8_t id) {
  static char tmp[MAX_JSON + 1];
  return id < SCRIPT_COUNT && storeLoad(id, tmp, sizeof(tmp));
}

bool saveScript(uint8_t id, const char *json, size_t len, char *err, size_t errCap) {
  if (id >= SCRIPT_COUNT) {
    snprintf(err, errCap, "unknown script");
    return false;
  }
  static Script tmp; // validation scratch (the running script is untouched)
  if (!parse(json, len, tmp, err, errCap)) return false;
  // Re-serialize minified (drops whitespace) so more fits and storage is canonical.
  static char out[MAX_JSON + 1];
  size_t n = 0;
  {
    // minify by copying everything outside of strings that is not whitespace
    bool inStr = false, esc = false;
    for (size_t i = 0; i < len && n < MAX_JSON; i++) {
      const char c = json[i];
      if (inStr) {
        out[n++] = c;
        if (esc)
          esc = false;
        else if (c == '\\')
          esc = true;
        else if (c == '"')
          inStr = false;
      } else if (c == '"') {
        inStr = true;
        out[n++] = c;
      } else if (c != ' ' && c != '\n' && c != '\r' && c != '\t') {
        out[n++] = c;
      }
    }
    out[n] = '\0';
  }
  if (!storeSave(id, out)) {
    snprintf(err, errCap, "could not write to flash");
    return false;
  }
  return true;
}

void resetScript(uint8_t id) {
  if (id < SCRIPT_COUNT) storeErase(id);
}

// ---- running a script --------------------------------------------------------

uint32_t deriveSeed(uint32_t scriptSeed, uint32_t stepIndex) {
  uint32_t h =
      scriptSeed * 2654435761u ^ (stepIndex + 0x9E3779B9u + (scriptSeed << 6) + (scriptSeed >> 2));
  h ^= h >> 15;
  h *= 2246822519u;
  h ^= h >> 13;
  return h ? h : 1;
}

static bool isOffStep(uint8_t i) {
  return modeAt(cur.steps[i].mode) == &mode_off;
}

static void startStep(uint8_t i) {
  const Step &s = cur.steps[i];
  const Mode *m = modeAt(s.mode);
  // fade source: the previous step's last frame (kept in snap by endStep)
  fadeFrames = (i > 0 && !isOffStep(i) && !isOffStep(i - 1)) ? FADE_FRAMES : 0;
  rng::seed(s.seed ? s.seed : deriveSeed(cur.seed, i));
  paletteCount = s.nColors;
  for (uint8_t c = 0; c < s.nColors; c++) palette[c] = s.colors[c];
  const char *t = stepText(cur, i);
  if (t) strlcpy(scrollText, t, sizeof(scrollText));
  setTextSpeed(s.speedMs);
  clearIntended();
  pixels.clear();
  if (m->reset) m->reset(V0);
  if (s.preset) {
    if (m == &mode_snake)
      snake::showPreset(s.preset, V0);
    else if (m == &mode_breakout)
      breakout::showPreset(s.preset, V0);
    else if (m == &mode_tetris)
      tetris::showPreset(s.preset, V0);
  }
  stepFrame = 0;
  subDone = 0;
  finSeen = false;
  finFrame = 0;
  stepStartFrame = frame;
  // length in frames; fixed steps carry the rounding so the total stays on the clock
  if (s.until == UNTIL_NONE) {
    const int32_t want = (int32_t)s.ms + carryMs;
    int32_t f = (want + FRAME_MS_SHOW / 2) / (int32_t)FRAME_MS_SHOW;
    if (f < 1) f = 1;
    carryMs = want - f * (int32_t)FRAME_MS_SHOW;
    capFrames = (uint32_t)f;
  } else {
    carryMs = 0;
    capFrames = ((uint32_t)s.ms + FRAME_MS_SHOW / 2) / FRAME_MS_SHOW;
    if (capFrames < 1) capFrames = 1;
  }
}

static void finishRun(State to) {
  st = to;
  runStateV = to;
  restore();
  Serial.print("Show: ");
  Serial.println(to == DONE ? "finished" : "idle");
}

static void endStep(uint32_t lastN, bool byEvent) {
  if (runN < MAX_STEPS) {
    run[runN].startMs = stepStartFrame * FRAME_MS_SHOW;
    run[runN].durMs = (lastN + 1) * FRAME_MS_SHOW;
    run[runN].byEvent = byEvent;
    measuredDur[curId][runN] = (uint16_t)(run[runN].durMs > 65535 ? 65535 : run[runN].durMs);
    runN++;
  }
  memcpy(snap, intendedRgb, sizeof(snap));
  stepIdx++;
  if (stepIdx >= cur.n) {
    haveMeasured[curId] = true;
    finishRun(DONE);
  } else {
    pendingStep = true; // started at the top of the next frame, so this frame's pixels survive
  }
}

static void drawOnce(const Mode *m, uint32_t vnow) {
  clearIntended();
  pixels.clear();
  m->draw(vnow);
}

static void renderFrame() {
  if (pendingStep) {
    pendingStep = false;
    startStep(stepIdx);
  }
  const Step &s = cur.steps[stepIdx];
  const Mode *m = modeAt(s.mode);
  const uint32_t n = stepFrame;
  // Sub-draws (turbo): the mode is drawn at show-relative times V0 + k*33 ms,
  // k = 0 at the first frame; frame n draws up to k = floor(n * turbo). The
  // last draw is what is shown. After the end event: one draw per frame again,
  // so the hold plays at normal speed.
  if (n == 0) {
    drawOnce(m, V0);
    subDone = 0;
  } else {
    const uint32_t target = finSeen ? subDone + 1 : (uint32_t)(((uint64_t)n * s.turboX10) / 10);
    while (subDone < target) { // turbo >= 1.0 so this draws at least once
      subDone++;
      drawOnce(m, V0 + subDone * FRAME_MS_SHOW);
    }
  }
  if (n < fadeFrames) { // crossfade from the previous step's last frame
    const uint32_t a = (n + 1) * 256u / (fadeFrames + 1u);
    for (uint8_t y = 0; y < HEIGHT; y++) {
      for (uint8_t x = 0; x < WIDTH; x++) {
        const uint16_t o = ((uint16_t)y * WIDTH + x) * 3;
        uint8_t c[3];
        for (uint8_t q = 0; q < 3; q++)
          c[q] = (uint8_t)((snap[o + q] * (256u - a) + intendedRgb[o + q] * a) >> 8);
        setXY(x, y, pixels.Color(c[0], c[1], c[2]));
      }
    }
  }
  if (s.until != UNTIL_NONE && !finSeen && m->isFinished && m->isFinished()) {
    finSeen = true;
    finFrame = n;
  }
  const uint32_t holdFrames = ((uint32_t)s.hold + FRAME_MS_SHOW / 2) / FRAME_MS_SHOW;
  const bool byEvent = finSeen && (n - finFrame) >= holdFrames;
  const bool byCap = (n + 1) >= capFrames;
  if (byEvent || byCap)
    endStep(n, byEvent);
  else
    stepFrame++;
}

static void begin(uint8_t id) {
  static char json[MAX_JSON + 1];
  static char err[96];
  curId = id < SCRIPT_COUNT ? id : 0;
  size_t n = scriptJson(curId, json, sizeof(json));
  if (!n || !parse(json, n, cur, err, sizeof(err))) { // a broken custom script: fall back
    Serial.print("Show: custom script rejected: ");
    Serial.println(err);
    const char *b = builtinJson(curId);
    parse(b, strlen(b), cur, err, sizeof(err));
  }
  last = curId;
  lastLoaded = true;
  frame = 0;
  stepIdx = 0;
  carryMs = 0;
  runN = 0;
  runScriptId = curId;
  runStateV = RUNNING;
  memset(snap, 0, sizeof(snap));
  borrow();
  st = RUNNING;
  pendingStep = true;
  Serial.print("Show: start ");
  Serial.println(scriptName(curId));
}

static void modeReset(uint32_t now) {
  nextFrameAt = now;
  begin(pendingStart ? curId : lastScript());
  pendingStart = false;
}

static void modeDraw(uint32_t) {
  if (st == RUNNING) {
    renderFrame();
    frame++;
  } else {
    pixels.clear(); // DONE / IDLE: dark (drawFrame() already cleared the intended buffer)
  }
}

void start(uint8_t id) {
  curId = id < SCRIPT_COUNT ? id : 0;
  last = curId;
  lastLoaded = true;
  storeSaveLast(curId);
  pendingStart = true;
  setMode((uint8_t)modeIndex("show")); // -> modeReset() -> begin(): always from t=0
}

void stop() {
  if (st == RUNNING) finishRun(DONE);
}

void leave() {
  if (st == RUNNING)
    finishRun(IDLE);
  else
    restore();
  st = IDLE;
}

bool due(uint32_t now) {
  if ((int32_t)(now - nextFrameAt) < 0) return false;
  nextFrameAt += FRAME_MS_SHOW;
  if ((int32_t)(now - nextFrameAt) > 100)
    nextFrameAt = now + FRAME_MS_SHOW; // stalled: resync, content unaffected
  return true;
}

Status status() {
  Status s{};
  s.state = st;
  s.script = st == IDLE ? last : curId;
  s.step = stepIdx;
  s.steps = st == IDLE ? 0 : cur.n;
  s.label = (st == RUNNING && stepIdx < cur.n) ? stepLabel(cur, stepIdx) : "";
  s.elapsedMs = (st == IDLE ? 0 : frame * FRAME_MS_SHOW);
  uint32_t tot = 0;
  if (st != IDLE) {
    for (uint8_t i = 0; i < cur.n; i++) {
      const Step &x = cur.steps[i];
      tot += haveMeasured[curId] && measuredDur[curId][i] ? measuredDur[curId][i]
                                                          : (x.est ? x.est : x.ms);
    }
  }
  s.totalMs = tot;
  return s;
}

uint8_t runSteps() {
  return runN;
}
StepRun runStep(uint8_t i) {
  return i < runN ? run[i] : StepRun{0, 0, 0};
}
uint8_t runScript() {
  return runScriptId;
}
State runState() {
  return runStateV;
}

} // namespace show

extern const Mode mode_show = {"show",          "Show",         GROUP_TOOLS, false,
                               show::modeReset, show::modeDraw, nullptr,     nullptr};
