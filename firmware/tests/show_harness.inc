// Show-mode test harness: plays a script through the REAL engine the way the
// board's loop() does (show::due() + drawFrame() + showLimited()), hashing
// every frame. Used by tests/sim.cpp and tests/show_tune.cpp.
#include <functional>

namespace sh {

struct Take {
  std::vector<uint32_t> hashes; // one per rendered frame (intended + panel buffer)
  std::vector<show::StepRun> steps;
  std::vector<uint8_t> stepMode; // registry index per step
  bool finished = false;
  uint32_t frames = 0;
  uint32_t totalMs = 0;
};

static uint32_t fnv(uint32_t h, const uint8_t *p, size_t n) {
  for (size_t i = 0; i < n; i++) {
    h ^= p[i];
    h *= 16777619u;
  }
  return h;
}

static uint32_t frameHash() {
  uint32_t h = 2166136261u;
  h = fnv(h, intendedRgb, sizeof(intendedRgb));
  h = fnv(h, (const uint8_t *)pixels.buf, sizeof(pixels.buf));
  return h;
}

// jitter: 0 = advance 1 ms per loop pass; 1 = random 1..7 ms (lumpy loop, like Wi-Fi traffic).
// perFrame(step, frameInStep, hash) is called after each rendered frame.
static Take play(uint8_t id, int jitter, std::function<void(uint8_t, uint32_t)> perFrame = nullptr,
                 uint32_t maxFrames = 20000) {
  Take t;
  uint32_t lcg = 12345u + (uint32_t)jitter * 777u;
  setBrightnessClamped(20);
  g_millis += 1000;
  show::start(id);
  assert(currentModeIs(mode_show));
  uint32_t lastStep = 0xFFFF;
  uint32_t inStep = 0;
  while (t.frames < maxFrames) {
    g_millis += jitter ? 1 + (lcg = lcg * 1664525u + 1013904223u) % 7u : 1;
    if (!show::due(g_millis)) continue;
    const show::Status s = show::status();
    if (s.state != show::RUNNING) break;
    drawFrame(g_millis);
    showLimited();
    t.hashes.push_back(frameHash());
    t.frames++;
    if (s.step != lastStep) {
      lastStep = s.step;
      inStep = 0;
    }
    if (perFrame) perFrame((uint8_t)s.step, inStep);
    inStep++;
  }
  t.finished = show::runState() == show::DONE;
  for (uint8_t i = 0; i < show::runSteps(); i++) {
    t.steps.push_back(show::runStep(i));
    t.totalMs = t.steps.back().startMs + t.steps.back().durMs;
  }
  return t;
}

// Dirty every piece of mode state a previous take could have left behind.
static void scramble(uint32_t seed) {
  rng::seed(seed);
  paletteCount = 3;
  palette[0] = 0x123456, palette[1] = 0xabcdef, palette[2] = 0x00ff00;
  setScrollText(String("zzz scrambled"));
  setTextSpeed(500);
  for (uint8_t i = 0; i < modeCount(); i++) {
    const Mode *m = modeAt(i);
    if (m == &mode_show || m == &mode_remote || m == &mode_clock || m == &mode_demo) continue;
    if (m->reset) m->reset(g_millis + i * 7919u);
    for (int f = 0; f < 150 + (int)(seed % 97); f++) {
      g_millis += 33;
      clearIntended();
      m->draw(g_millis);
    }
  }
  setTextSpeed(0);
  paletteCount = 0;
}

} // namespace sh
