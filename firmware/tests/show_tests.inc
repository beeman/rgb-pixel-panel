// Show mode tests (included by sim.cpp after remote_tests.inc): the glibc-
// identical RNG, frame-exact determinism (identical hashes for every frame of
// every run, with dirty state in between and a jittery loop), the real
// per-step timelines of both built-in scripts, crossfades, game events,
// script JSON validation + storage, settings borrowed and restored, the BOOT
// button, and the remote "busy" behavior.
#include "show_fakes.inc"
#include "show_harness.inc"

namespace st {

static std::vector<std::string> labels(uint8_t id) {
  static char json[show::MAX_JSON + 1];
  static show::Script s;
  char err[100];
  const size_t n = show::scriptJson(id, json, sizeof(json));
  assert(n && show::parse(json, n, s, err, sizeof(err)));
  std::vector<std::string> v;
  for (uint8_t i = 0; i < s.n; i++) v.push_back(std::string(modeAt(s.steps[i].mode)->key));
  return v;
}

static uint32_t digest(const std::vector<uint32_t> &h) {
  uint32_t d = 2166136261u;
  for (uint32_t x : h) {
    d ^= x;
    d *= 16777619u;
  }
  return d;
}

static void printTimeline(const char *name, const sh::Take &t,
                          const std::vector<std::string> &keys) {
  printf("  timeline %s (start s, length s, step):\n", name);
  for (size_t i = 0; i < t.steps.size(); i++)
    printf("    %2zu  %7.3f  %7.3f  %s%s\n", i + 1, t.steps[i].startMs / 1000.0,
           t.steps[i].durMs / 1000.0, keys[i].c_str(),
           t.steps[i].byEvent ? "  (ended by its event)" : "");
  printf("    total %.3f s = %u frames\n", t.totalMs / 1000.0, t.frames);
}

} // namespace st

static void testRng() {
#ifndef __GLIBC__
  // The reference is glibc's rand(); macOS libc uses a different generator.
  printf("rng: skipped (not glibc, run the sim on Linux to check rand() parity)\n");
  return;
#endif
  for (uint32_t seed : {0u, 1u, 2u, 7u, 12345u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu, 2026u}) {
    (srand)(seed); // glibc's own (the macro in this file would route to rng::)
    rng::seed(seed);
    for (int i = 0; i < 3000; i++) {
      const int g = (rand)();
      const int m = rng::rand31();
      if (g != m) {
        printf("rng mismatch seed %u at %d: glibc %d ours %d\n", seed, i, g, m);
        assert(false);
      }
    }
  }
  rng::seed(5);
  const long a = random(100), b = random(10, 20);
  rng::seed(5);
  assert(a == rng::random_(100) && b == rng::random_(10, 20) && b >= 10 && b < 20);
  assert(random(0) == 0 && random(-5) == 0 && random(7, 7) == 7);
  puts("rng: bit-identical to glibc rand() for 9 seeds x 3000 values; random() routes to it: ok");
}

static void testShowDeterminism() {
  setDefaultLayout();
  uint32_t dig[2] = {0, 0};
  size_t nFrames[2] = {0, 0};
  for (uint8_t id = 0; id < show::SCRIPT_COUNT; id++) {
    const sh::Take a = sh::play(id, 0);
    assert(a.finished && a.frames > 1000);
    sh::scramble(1000 + id);
    paletteCount = 2; // the user's own palette / text must not leak in
    palette[0] = 0xff00ff, palette[1] = 0x00ffff;
    setScrollText(String("LEAK"));
    const sh::Take b = sh::play(id, 1); // jittery loop timing
    sh::scramble(77 + id);
    const sh::Take c = sh::play(id, 0);
    assert(a.hashes.size() == b.hashes.size() && b.hashes.size() == c.hashes.size());
    size_t diff = 0, first = 0;
    for (size_t i = 0; i < a.hashes.size(); i++)
      if (a.hashes[i] != b.hashes[i] || a.hashes[i] != c.hashes[i]) {
        if (!diff) first = i;
        diff++;
      }
    if (diff) printf("  %s: %zu frames differ, first at %zu\n", show::scriptName(id), diff, first);
    assert(diff == 0);
    assert(a.steps.size() == b.steps.size() && a.steps.size() == c.steps.size());
    for (size_t i = 0; i < a.steps.size(); i++)
      assert(a.steps[i].startMs == b.steps[i].startMs && a.steps[i].durMs == c.steps[i].durMs &&
             a.steps[i].byEvent == c.steps[i].byEvent);
    dig[id] = st::digest(a.hashes);
    nFrames[id] = a.hashes.size();
    // restart from t=0 always: start again while running
    show::start(id);
    for (int i = 0; i < 40; i++) {
      g_millis += 33;
      if (show::due(g_millis)) {
        drawFrame(g_millis);
        showLimited();
      }
    }
    assert(show::status().state == show::RUNNING && show::status().step <= 1);
    show::start(id);
    assert(show::status().elapsedMs == 0 && show::status().step == 0);
    show::stop();
  }
  // A step's seed matters: change one and the frames must change.
  {
    const char *js = "{\"seed\":1,\"steps\":[{\"m\":\"rain\",\"ms\":2000,\"seed\":1}]}";
    const char *js2 = "{\"seed\":1,\"steps\":[{\"m\":\"rain\",\"ms\":2000,\"seed\":2}]}";
    char err[80];
    assert(show::saveScript(0, js, strlen(js), err, sizeof err));
    const sh::Take x = sh::play(0, 0);
    assert(show::saveScript(0, js2, strlen(js2), err, sizeof err));
    const sh::Take y = sh::play(0, 0);
    assert(st::digest(x.hashes) != st::digest(y.hashes));
    show::resetScript(0);
  }
  printf("show determinism: social %zu frames (digest %08x), full %zu frames (digest %08x):\n"
         "  3 takes each (clean, after scrambling every mode + a dirty palette/text with a jittery "
         "loop, after\n"
         "  another scramble) have identical hashes for every frame and identical step timelines: "
         "ok\n",
         nFrames[0], dig[0], nFrames[1], dig[1]);
}

static void testShowTimelines() {
  setDefaultLayout();
  for (uint8_t id = 0; id < show::SCRIPT_COUNT; id++) {
    uint8_t lastLen = 0;
    int snakeStart = -1, snakeMax = 0;
    int lines0 = (int)tetris::linesCleared(), tetrisOver = 0;
    bool won = false;
    auto keys = st::labels(id);
    const sh::Take t = sh::play(id, 0, [&](uint8_t step, uint32_t) {
      const Mode *m = modeAt(0);
      (void)m;
      (void)lastLen;
      if (keys[step] == "snake") {
        if (snakeStart < 0) snakeStart = snake::length();
        snakeMax = std::max<int>(snakeMax, snake::length());
      }
      if (keys[step] == "breakout" && breakout::won()) won = true;
      if (keys[step] == "tetris" && tetris::toppedOut()) tetrisOver = 1;
    });
    assert(t.finished);
    st::printTimeline(show::scriptName(id), t, keys);
    assert(keys.front() == "off" && keys.back() == "off");
    assert(t.steps.front().durMs >= 1980 && t.steps.front().durMs <= 2050); // 2 s lead-in
    assert(t.steps.size() == keys.size());
    for (size_t i = 1; i < t.steps.size(); i++) // contiguous: each step starts where the last ended
      assert(t.steps[i].startMs == t.steps[i - 1].startMs + t.steps[i - 1].durMs);
    const int lines = (int)tetris::linesCleared() - lines0;
    for (size_t i = 0; i < keys.size(); i++) {
      if (keys[i] == "breakout") assert(t.steps[i].byEvent && won);
      if (keys[i] == "tetris") assert(t.steps[i].byEvent && tetrisOver);
    }
    if (id == 0) { // social
      const double total = t.totalMs / 1000.0;
      assert(total >= 59.5 && total <= 60.5);
      const double tail = t.steps.back().durMs / 1000.0;
      assert(tail >= 1.0 && tail <= 2.0);
      assert(snakeMax - snakeStart >= 5); // the snake grabs at least 5 apples
      assert(lines >= 1 && lines <= 2);   // Tetris clears a line or two, then tops out
      printf("  social: %.3f s total (target 60 +-0.5); snake ate %d apples, breakout cleared the "
             "wall in %.1f s, "
             "tetris cleared %d line(s) then topped out\n",
             total, snakeMax - snakeStart, t.steps[7].durMs / 1000.0, lines);
    } else { // full
      assert(std::find(keys.begin(), keys.end(), "plasma") != keys.end());
      assert(keys[keys.size() - 2] == "fireworks");
      const double total = t.totalMs / 1000.0;
      assert(total > 170 && total < 195);
      printf("  full: %.3f s (%d:%04.1f) with plasma and a fireworks finale; breakout cleared in "
             "%.1f s, tetris failed after %.1f s\n",
             total, (int)(total / 60), total - 60 * (int)(total / 60),
             t.steps[11].durMs / 1000.0 - 1.0, t.steps[12].durMs / 1000.0 - 1.0);
    }
    // the built-in `est` values match what was measured (the progress bar's total)
    {
      static show::Script sc;
      char err[100];
      assert(
          show::parse(show::builtinJson(id), strlen(show::builtinJson(id)), sc, err, sizeof(err)));
      for (uint8_t i = 0; i < sc.n; i++)
        if (sc.steps[i].until != show::UNTIL_NONE) {
          assert(sc.steps[i].est && std::abs((int)sc.steps[i].est - (int)t.steps[i].durMs) <= 33);
          assert(t.steps[i].durMs < sc.steps[i].ms); // ended by the event, well under its cap
        }
    }
  }
  puts("show timelines: both scripts start with a 2 s dark lead-in, end dark, steps are "
       "contiguous, games hit their events,\n  built-in est values match the measured lengths: ok");
}

// Crossfades + step isolation: every step renders exactly as it does alone
// (seeded, reset), and its first 8 frames are the exact blend of the previous
// step's last frame and those isolated frames; cuts into and out of off.
static void testShowCrossfade() {
  setDefaultLayout();
  static char json[show::MAX_JSON + 1];
  static show::Script s;
  char err[100];
  const size_t n = show::scriptJson(0, json, sizeof(json));
  assert(show::parse(json, n, s, err, sizeof(err)));
  // per-frame intended buffers of the full run
  std::vector<std::array<uint8_t, NUM_LEDS * 3>> full;
  std::vector<uint8_t> stepOf;
  const sh::Take t = sh::play(0, 0, [&](uint8_t step, uint32_t) {
    std::array<uint8_t, NUM_LEDS * 3> a;
    memcpy(a.data(), intendedRgb, a.size());
    full.push_back(a);
    stepOf.push_back(step);
  });
  int fadedSteps = 0, cutSteps = 0;
  for (uint8_t i = 0; i < s.n; i++) {
    // isolated: the step alone, with the seed it gets in the full run
    char one[400];
    const show::Step &x = s.steps[i];
    const uint32_t seed = x.seed ? x.seed : show::deriveSeed(s.seed, i);
    // rebuild the step JSON from the full script text
    JsonDocument d;
    deserializeJson(d, json, n);
    JsonObject so = d["steps"][i].as<JsonObject>();
    so["seed"] = seed;
    JsonDocument wrap;
    wrap["seed"] = 1;
    wrap["steps"].add(so);
    serializeJson(wrap, one, sizeof(one));
    assert(show::saveScript(1, one, strlen(one), err, sizeof(err)));
    std::vector<std::array<uint8_t, NUM_LEDS * 3>> iso;
    sh::play(1, 0, [&](uint8_t, uint32_t) {
      std::array<uint8_t, NUM_LEDS * 3> a;
      memcpy(a.data(), intendedRgb, a.size());
      iso.push_back(a);
    });
    std::vector<size_t> at;
    for (size_t f = 0; f < stepOf.size(); f++)
      if (stepOf[f] == i) at.push_back(f);
    // lengths differ by at most a frame: the full run carries rounding between steps
    assert(!at.empty() && std::abs((int)iso.size() - (int)at.size()) <= 1);
    const size_t cmp = std::min(iso.size(), at.size());
    const bool prevOff = i == 0 || modeAt(s.steps[i - 1].mode) == &mode_off;
    const bool thisOff = modeAt(x.mode) == &mode_off;
    const bool fade = !prevOff && !thisOff;
    for (size_t k = 0; k < cmp; k++) {
      std::array<uint8_t, NUM_LEDS * 3> want = iso[k];
      if (fade && k < 8) {
        const uint32_t a = (k + 1) * 256u / 9u;
        const auto &prev = full[at[0] - 1];
        for (size_t b = 0; b < want.size(); b++)
          want[b] = (uint8_t)((prev[b] * (256u - a) + iso[k][b] * a) >> 8);
      }
      if (want != full[at[k]]) {
        printf("  step %d (%s) frame %zu differs from its isolated render%s\n", i + 1,
               modeAt(x.mode)->key, k, fade ? " (fade)" : "");
        assert(false);
      }
    }
    fadedSteps += fade;
    cutSteps += !fade;
  }
  show::resetScript(1);
  printf("show crossfade: each of the %u social steps renders frame-identically when played alone "
         "(own seed + reset);\n"
         "  8-frame (264 ms) blends into %d steps verified pixel-exact, %d cuts (into/out of off, "
         "and the lead-in): ok\n",
         s.n, fadedSteps, cutSteps);
  (void)t;
}

static void testShowJson() {
  char err[160];
  auto bad = [&](const char *js, const char *want) {
    err[0] = 0;
    const bool ok = show::saveScript(0, js, strlen(js), err, sizeof(err));
    if (ok || !strstr(err, want))
      printf("  expected rejection '%s' for %s, got ok=%d err='%s'\n", want, js, ok, err);
    assert(!ok && strstr(err, want));
  };
  auto good = [&](const char *js) {
    err[0] = 0;
    const bool ok = show::saveScript(0, js, strlen(js), err, sizeof(err));
    if (!ok) printf("  rejected good script %s: %s\n", js, err);
    assert(ok);
  };
  bad("", "bytes of JSON");
  bad("{not json", "bad JSON");
  bad("[1,2]", "steps");
  bad("{\"steps\":[]}", "1-40 steps");
  bad("{\"steps\":[{\"ms\":1000}]}", "step 1: \"m\"");
  bad("{\"steps\":[{\"m\":\"warp\",\"ms\":1000}]}", "unknown or not allowed");
  bad("{\"steps\":[{\"m\":\"demo\",\"ms\":1000}]}", "not allowed");
  bad("{\"steps\":[{\"m\":\"clock\",\"ms\":1000}]}", "not allowed");
  bad("{\"steps\":[{\"m\":\"rainbow\"}]}", "\"ms\"");
  bad("{\"steps\":[{\"m\":\"rainbow\",\"ms\":100}]}", "ms must be 300");
  bad("{\"steps\":[{\"m\":\"rainbow\",\"ms\":70000}]}", "ms must be");
  bad("{\"steps\":[{\"m\":\"off\",\"ms\":50}]}", "100..65000");
  bad("{\"steps\":[{\"m\":\"rainbow\",\"ms\":1000,\"text\":\"x\"}]}", "text is only for text");
  bad("{\"steps\":[{\"m\":\"text\",\"ms\":1000,\"text\":\"\"}]}", "1-64");
  bad("{\"steps\":[{\"m\":\"text\",\"ms\":1000,\"text\":\"caf\\u00e9\"}]}", "printable ASCII");
  bad("{\"steps\":[{\"m\":\"text\",\"ms\":1000,\"speed\":5}]}", "speed");
  bad("{\"steps\":[{\"m\":\"rainbow\",\"ms\":1000,\"speed\":50}]}", "speed");
  bad("{\"steps\":[{\"m\":\"rainbow\",\"ms\":1000,\"colors\":[\"red\"]}]}", "rrggbb");
  bad("{\"steps\":[{\"m\":\"rainbow\",\"ms\":1000,\"colors\":[\"ff0000\",\"00ff00\",\"0000ff\","
      "\"ffffff\",\"000000\"]}]}",
      "at most 4");
  bad("{\"steps\":[{\"m\":\"snake\",\"ms\":1000,\"until\":\"cleared\"}]}", "does not fit");
  bad("{\"steps\":[{\"m\":\"tetris\",\"ms\":1000,\"until\":\"cleared\"}]}", "does not fit");
  bad("{\"steps\":[{\"m\":\"rainbow\",\"ms\":1000,\"until\":\"gameover\"}]}", "does not fit");
  bad("{\"steps\":[{\"m\":\"snake\",\"ms\":1000,\"until\":\"soon\"}]}", "until must be");
  bad("{\"steps\":[{\"m\":\"snake\",\"ms\":1000,\"hold\":2000}]}", "hold");
  bad("{\"steps\":[{\"m\":\"snake\",\"ms\":1000,\"turbo\":9}]}", "turbo");
  bad("{\"steps\":[{\"m\":\"snake\",\"ms\":1000,\"turbo\":0.5}]}", "turbo");
  bad("{\"steps\":[{\"m\":\"rainbow\",\"ms\":1000,\"preset\":3}]}", "preset");
  bad("{\"steps\":[{\"m\":\"snake\",\"ms\":1000,\"preset\":99}]}", "preset");
  bad("{\"steps\":[{\"m\":\"snake\",\"ms\":1000,\"seed\":-1}]}", "seed");
  bad("{\"steps\":[{\"m\":\"rainbow\",\"ms\":1000,\"label\":\"this label is much too long for the "
      "page\"}]}",
      "label");
  { // 41 steps
    std::string js = "{\"steps\":[";
    for (int i = 0; i < 41; i++)
      js += std::string(i ? "," : "") + "{\"m\":\"rainbow\",\"ms\":1000}";
    js += "]}";
    bad(js.c_str(), "1-40 steps");
  }
  { // too long (> 3000 bytes)
    std::string js = "{\"steps\":[{\"m\":\"rainbow\",\"ms\":1000,\"label\":\"x\"}],\"pad\":\"" +
                     std::string(3100, 'p') + "\"}";
    bad(js.c_str(), "bytes of JSON");
  }
  { // text pool (420 bytes) overflow
    std::string js = "{\"steps\":[";
    for (int i = 0; i < 9; i++)
      js += std::string(i ? "," : "") + "{\"m\":\"text\",\"ms\":1000,\"text\":\"" +
            std::string(60, 'a') + "\"}";
    js += "]}";
    bad(js.c_str(), "too much text");
  }
  const int writes0 = show::g_storeWrites;
  bad("{\"steps\":[{\"m\":\"warp\",\"ms\":1000}]}", "unknown");
  assert(show::g_storeWrites == writes0); // a rejected script is never stored
  good("{\"steps\":[{\"m\":\"off\",\"ms\":100}]}");
  good("{\"seed\":9,\"steps\":[{\"m\":\"snake\",\"ms\":65000,\"until\":\"snake-dead\",\"hold\":0,"
       "\"turbo\":8,\"preset\":40,\"seed\":4294967295,\"est\":5000,\"label\":\"x\",\"extra\":1}]}");
  good("{\"steps\":[{\"m\":\"text\",\"ms\":3000,\"text\":\"Hi "
       "there\",\"speed\":500,\"colors\":[\"#00ff00\",\"ff0000\"]}]}");
  // stored minified, shown by scriptJson, reset to built-in
  const char *pretty =
      "{ \"seed\" : 3,\n \"steps\" : [ {\"m\":\"text\", \"ms\":3000, \"text\":\"a b  c\"} ] }";
  good(pretty);
  static char buf[show::MAX_JSON + 1];
  assert(show::isCustom(0) && show::scriptJson(0, buf, sizeof(buf)) > 0);
  assert(!strcmp(
      buf,
      "{\"seed\":3,\"steps\":[{\"m\":\"text\",\"ms\":3000,\"text\":\"a b  c\"}]}")); // spaces inside strings kept
  show::resetScript(0);
  assert(!show::isCustom(0));
  assert(show::scriptJson(0, buf, sizeof(buf)) == strlen(show::builtinJson(0)));
  // both built-ins are valid, within the size limit, and every `est` is the measured length
  for (uint8_t id = 0; id < show::SCRIPT_COUNT; id++) {
    static show::Script sc;
    const char *b = show::builtinJson(id);
    assert(strlen(b) <= show::MAX_JSON && show::parse(b, strlen(b), sc, err, sizeof(err)));
    printf("  built-in %s: %u steps, %zu bytes of %u\n", show::scriptName(id), sc.n, strlen(b),
           show::MAX_JSON);
  }
  // A custom text is what plays (text params are editable) and an edit survives "start".
  {
    good("{\"seed\":1,\"steps\":[{\"m\":\"text\",\"ms\":3000,\"text\":\"Hello!\",\"speed\":60}]}");
    const sh::Take a = sh::play(0, 0);
    good("{\"seed\":1,\"steps\":[{\"m\":\"text\",\"ms\":3000,\"text\":\"Pixels!\",\"speed\":60}]}");
    const sh::Take b = sh::play(0, 0);
    assert(st::digest(a.hashes) != st::digest(b.hashes));
    // Mid-run text shown is the script's, not the user's
    setScrollText(String("USER TEXT"));
    good("{\"seed\":1,\"steps\":[{\"m\":\"text\",\"ms\":3000,\"text\":\"Hello!\",\"speed\":60}]}");
    const sh::Take c = sh::play(0, 0);
    assert(st::digest(a.hashes) == st::digest(c.hashes));
    show::resetScript(0);
  }
  puts("show JSON: 33 invalid scripts rejected with a reason (and never stored), valid ones "
       "accepted, stored minified,\n"
       "  reset to built-in works, built-ins within 3000 bytes, edited text plays: ok");
}

static void testShowSettings() {
  setDefaultLayout();
  // The show borrows palette/text and gives them back, however it ends.
  paletteCount = 2;
  palette[0] = 0x112233, palette[1] = 0x445566;
  setScrollText(String("keep me"));
  const char *js = "{\"seed\":1,\"steps\":[{\"m\":\"text\",\"ms\":2000,\"text\":\"temp\","
                   "\"colors\":[\"ff0000\"]},"
                   "{\"m\":\"solid\",\"ms\":2000,\"colors\":[\"00ff00\",\"0000ff\"]}]}";
  char err[80];
  assert(show::saveScript(0, js, strlen(js), err, sizeof(err)));
  show::start(0);
  assert(saveSuspended);
  for (int i = 0; i < 20; i++) {
    g_millis += 33;
    if (show::due(g_millis)) {
      drawFrame(g_millis);
      showLimited();
    }
  }
  assert(paletteCount == 1 && palette[0] == 0xff0000 && !strcmp(scrollText, "temp"));
  setMode((uint8_t)modeIndex("rainbow")); // the user picks another mode
  assert(!saveSuspended && !show::busy());
  assert(paletteCount == 2 && palette[0] == 0x112233 && palette[1] == 0x445566 &&
         !strcmp(scrollText, "keep me"));
  // run to the end: restored too, and the board stays dark in show mode (no demo)
  show::start(0);
  sh::Take t;
  for (int i = 0; i < 500 && show::status().state == show::RUNNING; i++) {
    g_millis += 33;
    if (show::due(g_millis)) {
      drawFrame(g_millis);
      showLimited();
    }
  }
  assert(show::status().state == show::DONE && currentModeIs(mode_show));
  assert(paletteCount == 2 && !strcmp(scrollText, "keep me") && !saveSuspended);
  for (int i = 0; i < 100; i++) {
    g_millis += 33;
    if (show::due(g_millis)) {
      drawFrame(g_millis);
      showLimited();
    }
    for (int p = 0; p < 64; p++) assert(pixels.buf[p] == 0);
  }
  assert(currentModeIs(mode_show)); // still on "off", not in demo
  // stop mid-show: dark, stays in show mode (done)
  show::start(0);
  for (int i = 0; i < 10; i++) {
    g_millis += 33;
    if (show::due(g_millis)) {
      drawFrame(g_millis);
      showLimited();
    }
  }
  show::stop();
  assert(show::status().state == show::DONE && !show::busy() && paletteCount == 2);
  g_millis += 33;
  show::due(g_millis);
  drawFrame(g_millis);
  showLimited();
  for (int p = 0; p < 64; p++) assert(pixels.buf[p] == 0);
  // NVS never sees the show mode as the boot mode (settings.cpp falls back); not in demo rotation
  assert(!mode_show.demoEligible);
  show::resetScript(0);
  setMode((uint8_t)modeIndex("rainbow"));
  printf("show settings: palette/text borrowed and restored on end, stop and mode switch; saves "
         "suspended while running; dark after the end/stop in show mode (no demo); show is "
         "demo-ineligible: ok\n");
}

static void testBootButton() {
  Button b;
  uint32_t t = 0;
  auto feed = [&](uint32_t until, bool pressed) {
    Button::Event last = Button::NONE;
    int events = 0;
    for (; t < until; t++) {
      const Button::Event e = b.update(t, pressed);
      if (e != Button::NONE) {
        last = e;
        events++;
      }
    }
    return std::make_pair(last, events);
  };
  // held low through boot (download-mode strapping): never a press, even after release before arming
  b.begin(0);
  auto r = feed(1200, true);
  assert(r.second == 0 && !b.isArmed());
  r = feed(1700, true); // still held after the boot window: not armed, no event
  assert(r.second == 0 && !b.isArmed());
  r = feed(1760, false); // released: arms only after a stable released period
  assert(r.second == 0);
  r = feed(1900, false);
  assert(b.isArmed() && r.second == 0);
  // short press (150 ms), with contact bounce at both edges
  uint32_t t0 = t;
  for (int i = 0; i < 6; i++) {
    b.update(t++, i % 2 == 0);
  } // bounce
  r = feed(t0 + 200, true);
  assert(r.second == 0); // reported on release
  for (int i = 0; i < 6; i++) {
    auto e = b.update(t++, i % 2 == 0);
    assert(e == Button::NONE || e == Button::SHORT);
  }
  r = feed(t + 200, false);
  // exactly one SHORT in total for that press
  // a 20 ms glitch is ignored
  const uint32_t t1 = t;
  r = feed(t1 + 20, true);
  r = feed(t1 + 400, false);
  assert(r.second == 0);
  // short press -> exactly one SHORT
  const uint32_t t2 = t;
  int shorts = 0, longs = 0;
  for (; t < t2 + 120; t++) {
    auto e = b.update(t, true);
    shorts += e == Button::SHORT;
    longs += e == Button::LONG;
  }
  for (; t < t2 + 400; t++) {
    auto e = b.update(t, false);
    shorts += e == Button::SHORT;
    longs += e == Button::LONG;
  }
  assert(shorts == 1 && longs == 0);
  // long press (1.5 s): one LONG at ~1 s, nothing on release
  const uint32_t t3 = t;
  uint32_t longAt = 0;
  shorts = longs = 0;
  for (; t < t3 + 1500; t++) {
    auto e = b.update(t, true);
    if (e == Button::LONG) {
      longs++;
      longAt = t - t3;
    }
    shorts += e == Button::SHORT;
  }
  for (; t < t3 + 2000; t++) {
    auto e = b.update(t, false);
    shorts += e == Button::SHORT;
    longs += e == Button::LONG;
  }
  assert(longs == 1 && shorts == 0 && longAt >= 1000 && longAt <= 1100);
  // 950 ms hold is still a short press
  const uint32_t t4 = t;
  shorts = longs = 0;
  for (; t < t4 + 950; t++) {
    auto e = b.update(t, true);
    shorts += e == Button::SHORT;
    longs += e == Button::LONG;
  }
  for (; t < t4 + 1300; t++) {
    auto e = b.update(t, false);
    shorts += e == Button::SHORT;
    longs += e == Button::LONG;
  }
  assert(shorts == 1 && longs == 0);
  // millis() wrap in the middle of a press
  Button w;
  w.begin(0xFFFFFFFFu - 3000);
  uint32_t tw = 0xFFFFFFFFu - 3000;
  for (; tw != 0xFFFFFFFFu - 1000; tw++) w.update(tw, false);
  assert(w.isArmed());
  int wl = 0;
  for (uint32_t k = 0; k < 1500; k++, tw++) wl += w.update(tw, true) == Button::LONG;
  assert(wl == 1);
  puts("BOOT button: held through boot ignored, bounce and 20 ms glitches filtered, short = 1 "
       "SHORT on release,\n"
       "  hold >= 1 s = 1 LONG (none on release), 950 ms is still short, millis() wrap safe: ok");
}

static void testShowRemote() {
  using namespace rt;
  setDefaultLayout();
  resetSession();
  connect(false, 5);
  // start the show locally while "managed" (the policy is the API layer's; show::start is always allowed)
  assert(session::managed());
  show::start(0);
  assert(show::busy() && currentModeIs(mode_show));
  const uint32_t drops0 = session::drops(), sd0 = show::droppedRemote();
  clearOut();
  // frames: ignored (no switch to remote mode), counted, no nack, link alive
  bin(frame(1, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 255, 0, 0)));
  bin(frame(2, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 255, 0, 0)));
  assert(currentModeIs(mode_show) && show::busy());
  assert(session::drops() == drops0 + 2 && show::droppedRemote() == sd0 + 2);
  // mode command: refused with an explanation (panel.v1 has no "busy" code)
  sendT("{\"t\":\"mode\",\"seq\":3,\"key\":\"fire\"}");
  JsonDocument nk;
  assert(lastOf("nack", nk, 3) && !strcmp(nk["code"] | "", "bad_mode") &&
         strstr(nk["msg"] | "", "busy"));
  assert(currentModeIs(mode_show) && show::busy());
  // config still applies; hb reports mode "show"; the report stream keeps flowing
  sendT("{\"t\":\"config\",\"seq\":4,\"brightnessCap\":30,\"reportFps\":5}");
  assert(acked(4) && effectiveBrightness() <= 30);
  clearOut();
  run(16000); // > one hb period; the show runs on (the 20 s fail-safe / idle must not cut in either)
  JsonDocument hb;
  assert(lastOf("hb", hb) && !strcmp(hb["mode"] | "", "show"));
  assert(countOf("hb") >= 1 && !bins.empty());
  // link drops for > 20 s: fail-safe must not touch the show
  session::onDisconnected(g_millis);
  run(25000);
  assert(currentModeIs(mode_show));
  // reconnect: hello_ack applies idle only when not busy
  connect(false, 5);
  assert(currentModeIs(mode_show) && show::busy());
  // kill ("blank") still works and ends the show
  sendT("{\"t\":\"blank\",\"seq\":9,\"reason\":\"test\"}");
  assert(session::killed() && !show::busy() && currentModeIs(mode_off));
  sendT("{\"t\":\"resume\",\"seq\":10}");
  assert(!session::killed());
  setRemoteBrightnessCap(255);
  printf("show + remote: frames dropped and counted (link alive, hb says \"show\"), mode commands "
         "nacked bad_mode \"busy: show running\",\n"
         "  config applied, 20 s fail-safe and reconnect do not interrupt, blank (kill) ends the "
         "show: ok\n");
}

static void testShowAll() {
  // show is registered, not demo-eligible, safe to draw cold, and mode switching round-trips
  assert(modeIndex("show") >= 0 && !mode_show.demoEligible);
  setMode((uint8_t)modeIndex("show"));
  for (int i = 0; i < 300; i++) {
    g_millis += 33;
    if (show::due(g_millis)) {
      drawFrame(g_millis);
      showLimited();
    }
  }
  setMode((uint8_t)modeIndex("rainbow"));
  assert(!show::busy());
  puts("show mode registry: present, not in the demo rotation, draws cold, leaves cleanly: ok");
}

static void showTests() {
  puts("-- show mode --");
  testRng();
  testShowJson();
  testShowDeterminism();
  testShowTimelines();
  testShowCrossfade();
  testShowSettings();
  testBootButton();
  testShowRemote();
  testShowAll();
  puts("show tests: ok");
}
