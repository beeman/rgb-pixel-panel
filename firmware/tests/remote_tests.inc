// panel.v1 tests: codec golden bytes + validateModeParams parity with
// backend/protocol.ts, remote-mode layout mapping (32 combos), the setXY()
// shadow buffer, and the session state machine driven with message sequences a
// backend sends (smoke / faults / reconnect / idle / soak), plus timers: hb, coalesced acks, durationMs, 20 s fail-safe,
// 45 s silence, backoff, kill persistence and the managed policy.
#include <vector>

namespace rt {

std::vector<std::string> texts;         // JSON the device sent
std::vector<std::vector<uint8_t>> bins; // binaries the device sent
int closes = 0;
std::string lastWhy;
std::vector<bool> persisted; // persistKilled() calls
uint32_t clockSetTo = 0;

void ioText(const char *s, size_t n) {
  texts.emplace_back(s, n);
}
void ioBin(const uint8_t *b, size_t n) {
  bins.emplace_back(b, b + n);
}
void ioClose(const char *why) {
  closes++;
  lastWhy = why ? why : "";
}
void ioKill(bool k) {
  persisted.push_back(k);
}
void ioClock(uint32_t e) {
  clockSetTo = e;
}
int ioRssi() {
  return -52;
}
uint32_t ioHeap() {
  return 123456;
}

const session::IO IO{ioText, ioBin, ioClose, ioKill, ioClock, ioRssi, ioHeap};
const session::DeviceInfo DEV{"panel-sim", FW_VERSION, "poweron"};

void clearOut() {
  texts.clear();
  bins.clear();
}

// Last device message of type t (parsed), or null doc.
bool lastOf(const char *t, JsonDocument &out, uint32_t seq = 0) {
  for (auto it = texts.rbegin(); it != texts.rend(); ++it) {
    JsonDocument d;
    if (deserializeJson(d, *it)) continue;
    if (strcmp(d["t"] | "", t) != 0) continue;
    if (seq && (d["seq"] | 0u) != seq) continue;
    out = d;
    return true;
  }
  return false;
}
int countOf(const char *t) {
  int n = 0;
  for (auto &s : texts) {
    JsonDocument d;
    if (!deserializeJson(d, s) && strcmp(d["t"] | "", t) == 0) n++;
  }
  return n;
}

std::vector<uint8_t> frame(uint32_t seq, uint8_t w, uint8_t h, uint16_t dur,
                           const std::vector<uint8_t> &rgb, uint8_t type = panel::BIN_FRAME) {
  std::vector<uint8_t> b(panel::FRAME_HEADER_BYTES + rgb.size());
  panel::FrameHeader hd{type, panel::PROTOCOL_VERSION, 0, seq, w, h, panel::FMT_RGB888, dur};
  panel::encodeFrameHeader(hd, b.data());
  memcpy(b.data() + panel::FRAME_HEADER_BYTES, rgb.data(), rgb.size());
  return b;
}
std::vector<uint8_t> fill(uint8_t w, uint8_t h, uint8_t r, uint8_t g, uint8_t b) {
  std::vector<uint8_t> v(w * h * 3);
  for (int i = 0; i < w * h; i++) v[i * 3] = r, v[i * 3 + 1] = g, v[i * 3 + 2] = b;
  return v;
}

// Advance simulated time, running the main loop pieces (session timers +
// drawing) every 10 ms.
void run(uint32_t ms) {
  for (uint32_t t = 0; t < ms; t += 10) {
    g_millis += 10;
    session::tick(g_millis);
    if (g_millis - lastFrameAt >= FRAME_MS) {
      lastFrameAt = g_millis;
      if (session::killed()) {
        clearIntended();
        pixels.clear();
      } else
        drawFrame(g_millis);
    }
  }
}
void sendT(const std::string &s) {
  session::onText(s.data(), s.size(), g_millis);
}
void bin(const std::vector<uint8_t> &b) {
  session::onBinary(b.data(), b.size(), g_millis);
}
bool acked(uint32_t seq) {
  JsonDocument d;
  return lastOf("ack", d) && (d["seq"] | 0u) >= seq;
}
std::string nackCode(uint32_t seq) {
  JsonDocument d;
  return lastOf("nack", d, seq) ? std::string(d["code"] | "") : std::string();
}

std::string helloAck(bool killed = false, int cap = 40, int fps = 0,
                     const char *idle = "{\"key\":\"demo\"}", int hb = 15) {
  char b[400];
  snprintf(
      b, sizeof(b),
      "{\"t\":\"hello_ack\",\"v\":1,\"session\":\"s\",\"serverTimeMs\":1796000000000,\"hbSec\":%d,"
      "\"killed\":%s,\"brightnessCap\":%d,\"reportFps\":%d,\"idle\":%s}",
      hb, killed ? "true" : "false", cap, fps, idle);
  return b;
}

// Connect + hello + hello_ack, as the mock backend does.
void connect(bool killed = false, int fps = 0, int hb = 15) {
  session::onConnected(g_millis);
  sendT(helloAck(killed, 40, fps, "{\"key\":\"demo\"}", hb));
}

} // namespace rt

static void testCodec() {
  // Golden vector from backend/test/protocol.test.ts / backend/PROTOCOL.md §6.
  const uint8_t gold[] = {0x02, 0x01, 0x01, 0x04, 0x03, 0x02, 0x01, 0x02, 0x01,
                          0x00, 0x06, 0x05, 9,    8,    7,    6,    5,    4};
  panel::FrameHeader h;
  bool seqOk;
  assert(panel::decodeFrame(gold, sizeof(gold), h, seqOk, nullptr) == panel::NACK_NONE);
  assert(h.type == panel::BIN_FRAME_REPORT && h.version == 1 && h.flags == panel::FLAG_LOCAL &&
         h.seq == 0x01020304 && h.w == 2 && h.h == 1 && h.fmt == 0 && h.durationMs == 0x0506);
  uint8_t enc[12];
  panel::encodeFrameHeader(h, enc);
  assert(memcmp(enc, gold, 12) == 0);
  // 8x8 = 204 B round trip; 32x32 = 3084 B.
  auto f = rt::frame(0xdeadbeef, 8, 8, 1500, rt::fill(8, 8, 1, 2, 3));
  assert(f.size() == 204);
  assert(panel::decodeFrame(f.data(), f.size(), h, seqOk, nullptr) == panel::NACK_NONE);
  assert(h.seq == 0xdeadbeef && h.durationMs == 1500 && f[12] == 1 && f[13] == 2 && f[14] == 3);
  assert(rt::frame(1, 32, 32, 0, rt::fill(32, 32, 0, 0, 0)).size() == 3084);
  // Rejections: truncated, wrong length, wrong version, zero grid, bad fmt/type.
  uint8_t five[5] = {};
  assert(panel::decodeFrame(five, 5, h, seqOk, nullptr) == panel::NACK_BAD_FRAME && !seqOk);
  auto good = rt::frame(1, 2, 2, 0, rt::fill(2, 2, 0, 0, 0));
  assert(panel::decodeFrame(good.data(), good.size() - 1, h, seqOk, nullptr) ==
             panel::NACK_BAD_FRAME &&
         seqOk);
  auto v = good;
  v[1] = 2;
  assert(panel::decodeFrame(v.data(), v.size(), h, seqOk, nullptr) == panel::NACK_BAD_VERSION);
  auto z = good;
  z[7] = 0;
  assert(panel::decodeFrame(z.data(), z.size(), h, seqOk, nullptr) == panel::NACK_BAD_FRAME);
  auto fm = good;
  fm[9] = 1;
  assert(panel::decodeFrame(fm.data(), fm.size(), h, seqOk, nullptr) == panel::NACK_BAD_FRAME);
  auto ty = good;
  ty[0] = 7;
  assert(panel::decodeFrame(ty.data(), ty.size(), h, seqOk, nullptr) == panel::NACK_BAD_FRAME);

  // validateModeParams parity (same cases as backend/protocol.ts + a few more).
  auto P = []() { return panel::ModeParams(); };
  panel::ModeParams p = P();
  p.hasText = true, p.text = "HI", p.textLen = 2, p.hasColors = true, p.colorCount = 2;
  p.colors[0] = "14f195", p.colors[1] = "9945ff", p.hasBrightness = true, p.brightness = 10;
  assert(panel::validateModeParams(p, 32, 40) == nullptr);
  std::string x33(33, 'x');
  p = P();
  p.hasText = true, p.text = x33.c_str(), p.textLen = 33;
  assert(panel::validateModeParams(p, 32, 40));
  p = P();
  p.hasText = true, p.text = "h\xc3\xa9llo", p.textLen = 6;
  assert(panel::validateModeParams(p, 32, 40));
  p = P();
  p.hasColors = true, p.colorCount = 1, p.colors[0] = "zzzzzz";
  assert(panel::validateModeParams(p, 32, 40));
  p = P();
  p.hasColors = true, p.colorCount = 5;
  for (int i = 0; i < 5; i++) p.colors[i] = "000000";
  assert(panel::validateModeParams(p, 32, 40));
  p = P();
  p.hasBrightness = true, p.brightness = 41;
  assert(panel::validateModeParams(p, 32, 40));
  p = P();
  p.hasBrightness = true, p.brightness = 40;
  assert(!panel::validateModeParams(p, 32, 40));
  p = P();
  p.hasBrightness = true, p.brightness = 1.5;
  assert(panel::validateModeParams(p, 32, 40));
  p = P();
  p.hasColors = true, p.colorCount = 1, p.colors[0] = "14F195"; // HEX6 is lowercase
  assert(panel::validateModeParams(p, 32, 40));
  std::string x32(32, 'x');
  p = P();
  p.hasText = true, p.text = x32.c_str(), p.textLen = 32;
  assert(!panel::validateModeParams(p, 32, 40));
  // Allowlist
  for (const char *k : {"solid", "sparkle", "rain", "text", "fire", "solana", "rainbow", "plasma",
                        "heart", "off", "demo", "remote"})
    assert(panel::isRemoteMode(k) && modeIndex(k) >= 0);
  for (const char *k : {"calibrate", "snake", "pong", "clock", "life", "nonexistent", ""})
    assert(!panel::isRemoteMode(k));
  // URLs
  panel::WsUrl u;
  assert(panel::parseWsUrl("ws://192.168.1.50:8787/v1/device", u) && !u.secure && u.port == 8787 &&
         !strcmp(u.host, "192.168.1.50") && !strcmp(u.path, "/v1/device"));
  assert(panel::parseWsUrl("wss://panel.example/v1/device", u) && u.secure && u.port == 443);
  assert(panel::parseWsUrl("ws://h", u) && !strcmp(u.path, "/") && u.port == 80);
  for (const char *bad :
       {"http://x/", "ws://", "ws://:80/", "ws://h:0/", "ws://h:99999/", "ws://h x/", "ws://h:/"})
    assert(!panel::parseWsUrl(bad, u));
  // Backoff: 1,2,4..60 s +-20 %, reset after 30 s up.
  panel::Backoff b;
  uint32_t lo[8], hi[8];
  for (int i = 0; i < 8; i++) lo[i] = b.next(0.0);
  b.reset();
  for (int i = 0; i < 8; i++) hi[i] = b.next(0.999999);
  const uint32_t base[8] = {1000, 2000, 4000, 8000, 16000, 32000, 60000, 60000};
  for (int i = 0; i < 8; i++)
    assert(lo[i] == base[i] * 8 / 10 && hi[i] >= base[i] * 119 / 100 && hi[i] <= base[i] * 12 / 10);
  b.connected(1000);
  b.disconnected(1000 + 29999);
  assert(b.baseMs == 60000);
  b.connected(1000);
  b.disconnected(1000 + 30000);
  assert(b.baseMs == 1000);
  printf("panel.v1 codec: golden bytes identical, 204/3084-byte frames, 6 rejection cases, "
         "validateModeParams parity (11 cases), allowlist, URLs, backoff 1..60 s +-20%%: ok\n");
}

static void testRemoteLayout() {
  // Gradient frame, every one of the 32 layout combos: LEDs get a permutation
  // of the 64 distinct colors, each at xy(x, y), and the shadow buffer holds
  // the frame unchanged (logical order).
  std::vector<uint8_t> grad(NUM_LEDS * 3);
  for (int y = 0; y < HEIGHT; y++)
    for (int x = 0; x < WIDTH; x++) {
      uint8_t *p = &grad[(y * WIDTH + x) * 3];
      p[0] = (uint8_t)(x * 32 + 7), p[1] = 40, p[2] = (uint8_t)(y * 32 + 7);
    }
  remotemode::setFrame(grad.data());
  int combos = 0;
  for (int rot : {0, 90, 180, 270})
    for (int fx = 0; fx < 2; fx++)
      for (int cm = 0; cm < 2; cm++)
        for (int sp = 0; sp < 2; sp++) {
          layoutRotate = rot;
          layoutFlipX = fx;
          layoutColMajor = cm;
          layoutSerpentine = sp;
          setMode((uint8_t)modeIndex("remote"));
          drawFrame(g_millis);
          std::set<uint32_t> seen;
          for (int y = 0; y < HEIGHT; y++)
            for (int x = 0; x < WIDTH; x++) {
              const uint8_t *p = &grad[(y * WIDTH + x) * 3];
              assert(pixels.buf[xy(x, y)] == pixels.Color(p[0], p[1], p[2]));
            }
          for (int k = 0; k < NUM_LEDS; k++) seen.insert(pixels.buf[k]);
          assert((int)seen.size() == NUM_LEDS);
          assert(memcmp(intendedRgb, grad.data(), grad.size()) == 0);
          combos++;
        }
  setDefaultLayout();
  // Default layout = Bee's panel: frame (0,0) red lands physically top-left.
  std::vector<uint8_t> dot(NUM_LEDS * 3, 0);
  dot[0] = 255;
  remotemode::setFrame(dot.data());
  drawFrame(g_millis);
  uint32_t phys[8][8];
  toPhysical(phys);
  assert(phys[0][0] == pixels.Color(255, 0, 0));
  printf("remote mode: gradient frame is a permutation of the LEDs in all %d layout combos, "
         "(0,0) lands top-left on the default panel, shadow = frame: ok\n",
         combos);

  // Shadow buffer: every mode writes through setXY() (no direct
  // setPixelColor/fill that would bypass FRAME_REPORT / /api/frame).
  int frames = 0;
  for (int rot : {0, 90})
    for (uint8_t i = 0; i < modeCount(); i++) {
      layoutRotate = rot;
      g_millis = 1000;
      setMode(i);
      for (uint32_t t = 0; t < 6000; t += FRAME_MS) {
        g_millis += FRAME_MS;
        drawFrame(g_millis);
        for (int y = 0; y < HEIGHT; y++)
          for (int x = 0; x < WIDTH; x++) {
            const uint8_t *p = intendedRgb + (y * WIDTH + x) * 3;
            if (pixels.buf[xy(x, y)] != pixels.Color(p[0], p[1], p[2])) {
              printf("shadow mismatch: mode %s at %d,%d\n", modeAt(i)->key, x, y);
              assert(false);
            }
          }
        frames++;
      }
    }
  setDefaultLayout();
  printf("shadow buffer: %u modes x 2 rotations, %d frames, intended colors == LEDs: ok\n",
         modeCount(), frames);
  // Not demo-eligible, not in the page's demo group.
  assert(!mode_remote.demoEligible && mode_remote.group == GROUP_TOOLS);
}

static void resetSession(bool killedAtBoot = false) {
  rt::clearOut();
  rt::persisted.clear();
  rt::closes = 0;
  setRemoteBrightnessCap(255);
  setBrightnessClamped(DEFAULT_BRIGHTNESS);
  setDefaultLayout();
  g_millis = 100000;
  lastFrameAt = 0;
  setMode((uint8_t)modeIndex("rainbow"));
  session::onDisconnected(g_millis);
  session::begin(rt::IO, rt::DEV, killedAtBoot, true, g_millis);
  session::releaseManaged(false);
}

static void testSessionSmokeFaults() {
  using namespace rt;
  resetSession();
  // hello on connect
  session::onConnected(g_millis);
  JsonDocument hello;
  assert(lastOf("hello", hello));
  assert((hello["v"] | 0) == 1 && hello["grid"]["w"] == WIDTH && hello["grid"]["h"] == HEIGHT);
  assert(!strcmp(hello["deviceId"] | "", "panel-sim") && !strcmp(hello["fmts"][0] | "", "rgb888"));
  assert((hello["maxBrightness"] | 0) == MAX_BRIGHTNESS && hello["modes"].size() == modeCount());
  assert((hello["limits"]["maxFrameFps"] | 0) == 15 && (hello["limits"]["maxTextLen"] | 0) == 32);
  assert(hello["token"].isNull()); // the token never travels in JSON
  printf("  hello: %zu bytes\n", texts.back().size());
  // Commands before hello_ack are not applied.
  sendT("{\"t\":\"mode\",\"seq\":1,\"key\":\"fire\"}");
  bin(frame(1, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 255, 0, 0)));
  assert(currentModeIs(mode_rainbow) && countOf("ack") == 0 && session::drops() == 1);
  assert(!session::managed());
  sendT(helloAck());
  assert(session::helloAcked() && session::managed() && currentModeIs(mode_demo)); // idle = demo
  assert(remoteBrightnessCap == 40 && clockSetTo == 1796000000u);
  uint32_t seq = 0;
  // smoke: frames -> remote mode, coalesced ack within 250 ms
  bin(frame(++seq, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 255, 0, 0)));
  assert(currentModeIs(mode_remote));
  run(300);
  assert(acked(seq) && pixels.buf[0] == pixels.Color(255, 0, 0));
  // burst of 10 frames in one go: one ack with the highest seq
  clearOut();
  for (int i = 0; i < 10; i++)
    bin(frame(++seq, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 0, (uint8_t)(i * 20), 0)));
  run(300);
  assert(countOf("ack") == 1 && acked(seq));
  // text mode with params
  ++seq;
  sendT("{\"t\":\"mode\",\"seq\":" + std::to_string(seq) +
        ",\"key\":\"text\",\"params\":{\"text\":\"HELLO BEE\",\"colors\":[\"14f195\"]}}");
  assert(acked(seq) && currentModeIs(mode_text) && !strcmp(scrollText, "HELLO BEE") &&
         paletteCount == 1 && palette[0] == 0x14f195);
  ++seq;
  sendT("{\"t\":\"mode\",\"seq\":" + std::to_string(seq) + ",\"key\":\"rainbow\"}");
  assert(acked(seq) && currentModeIs(mode_rainbow));
  // kill
  ++seq;
  sendT("{\"t\":\"blank\",\"seq\":" + std::to_string(seq) + ",\"reason\":\"mock kill\"}");
  assert(acked(seq) && session::killed() && persisted.size() == 1 && persisted[0]);
  run(100);
  for (int k = 0; k < NUM_LEDS; k++) assert(pixels.buf[k] == 0);
  ++seq;
  bin(frame(seq, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 0, 0, 255)));
  assert(nackCode(seq) == "killed");
  const uint32_t killedFrameSeq = seq;
  ++seq;
  sendT("{\"t\":\"mode\",\"seq\":" + std::to_string(seq) + ",\"key\":\"fire\"}");
  assert(nackCode(seq) == "killed");
  ++seq;
  sendT("{\"t\":\"resume\",\"seq\":" + std::to_string(seq) + "}");
  assert(acked(seq) && !session::killed() && persisted.size() == 2 && !persisted[1] &&
         currentModeIs(mode_demo));
  (void)killedFrameSeq;
  ++seq;
  sendT("{\"t\":\"config\",\"seq\":" + std::to_string(seq) + ",\"brightnessCap\":10}");
  assert(acked(seq) && remoteBrightnessCap == 10 && effectiveBrightness() <= 10);
  // hb within hbSec (15 s)
  clearOut();
  run(15100);
  JsonDocument hb;
  assert(lastOf("hb", hb));
  assert(hb["up"].is<uint32_t>() && (hb["rssi"] | 0) == -52 && (hb["heap"] | 0) == 123456 &&
         hb["ma"].is<int>() && !strcmp(hb["mode"] | "", "demo") && (hb["killed"] | true) == false &&
         (hb["brightness"] | 99) <= 10 && (hb["seq"] | 0u) == seq);
  printf("session smoke: hello, no commands before hello_ack, frames -> remote + coalesced ack, "
         "text/rainbow, "
         "blank -> dark + persisted + nack killed, resume -> idle, config cap, hb: ok\n");

  // faults
  ++seq;
  bin(frame(seq, WIDTH + 1, HEIGHT, 0, fill(WIDTH + 1, HEIGHT, 9, 9, 9)));
  assert(nackCode(seq) == "bad_grid");
  for (const char *k : {"calibrate", "nonexistent", "snake", "clock"}) {
    ++seq;
    sendT("{\"t\":\"mode\",\"seq\":" + std::to_string(seq) + ",\"key\":\"" + k + "\"}");
    assert(nackCode(seq) == "bad_mode");
  }
  ++seq;
  sendT("{\"t\":\"mode\",\"seq\":" + std::to_string(seq) +
        ",\"key\":\"text\",\"params\":{\"text\":\"" + std::string(200, 'x') + "\"}}");
  assert(nackCode(seq) == "bad_params");
  ++seq;
  sendT("{\"t\":\"mode\",\"seq\":" + std::to_string(seq) +
        ",\"key\":\"solid\",\"params\":{\"brightness\":255}}");
  assert(nackCode(seq) == "bad_params"); // cap is 10 now
  ++seq;
  sendT("{\"t\":\"mode\",\"seq\":" + std::to_string(seq) +
        ",\"key\":\"solid\",\"params\":{\"colors\":[\"ff0000\",1]}}");
  assert(nackCode(seq) == "bad_params");
  clearOut();
  const uint8_t trunc[3] = {panel::BIN_FRAME, 1, 0};
  session::onBinary(trunc, 3, g_millis);
  JsonDocument nk;
  assert(lastOf("nack", nk) && !strcmp(nk["code"] | "", "bad_frame") &&
         (nk["seq"] | 0u) == session::lastSeq());
  auto vf = frame(seq + 1, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 1, 1, 1));
  vf[1] = 2;
  bin(vf);
  assert(nackCode(seq + 1) == "bad_version");
  const uint32_t stale = ++seq, s2 = ++seq;
  sendT("{\"t\":\"mode\",\"seq\":" + std::to_string(s2) + ",\"key\":\"plasma\"}");
  assert(acked(s2) && currentModeIs(mode_plasma));
  sendT("{\"t\":\"mode\",\"seq\":" + std::to_string(stale) + ",\"key\":\"fire\"}");
  assert(nackCode(stale) == "stale_seq" && currentModeIs(mode_plasma));
  const uint32_t d0 = session::drops();
  bin(frame(stale, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 1, 2, 3))); // stale frame: silent drop
  assert(session::drops() == d0 + 1 && currentModeIs(mode_plasma) &&
         nackCode(stale) == "stale_seq");
  clearOut();
  sendT("{\"t\":\"dance\",\"seq\":999}");
  JsonDocument er;
  assert(lastOf("error", er) && !strcmp(er["code"] | "", "unknown_type"));
  sendT("{\"t\":\"mode\",\"key\":\"fire\"}");
  assert(nackCode(0) == "bad_params");
  sendT("not json");
  assert(lastOf("error", er) && !strcmp(er["code"] | "", "bad_json"));
  // unknown fields ignored
  ++seq;
  sendT("{\"t\":\"mode\",\"seq\":" + std::to_string(seq) +
        ",\"key\":\"fire\",\"future\":{\"x\":1}}");
  assert(acked(seq) && currentModeIs(mode_fire));
  printf("session faults: bad_grid, bad_mode (calibrate/unknown/games/clock), bad_params (text, "
         "brightness, "
         "color type), bad_frame (truncated, seq=lastSeq), bad_version, stale_seq, stale frame "
         "dropped, "
         "unknown_type, bad_json, unknown fields ignored: ok\n");
}

static void testSessionTimers() {
  using namespace rt;
  // durationMs: show 2 s then idle.
  resetSession();
  connect();
  bin(frame(1, WIDTH, HEIGHT, 2000, fill(WIDTH, HEIGHT, 0, 0, 200)));
  assert(currentModeIs(mode_remote));
  run(1900);
  assert(currentModeIs(mode_remote));
  run(200);
  assert(currentModeIs(mode_demo));
  // durationMs 0 holds (no 10 s timeout any more: panel.v1 says hold).
  bin(frame(2, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 0, 0, 200)));
  run(60000);
  assert(currentModeIs(mode_remote));
  // Fail-safe: link lost -> idle after 20 s (not before); once per outage.
  session::onDisconnected(g_millis);
  assert(!session::managed());
  run(19000);
  assert(currentModeIs(mode_remote));
  run(1200);
  assert(currentModeIs(mode_demo));
  setMode((uint8_t)modeIndex("fire")); // local choice while offline sticks
  run(60000);
  assert(currentModeIs(mode_fire));
  // Fail-safe at boot when the backend never answers, with the idle of the last session.
  resetSession();
  connect();
  session::onConnected(g_millis);
  sendT(helloAck(false, 40, 0,
                 "{\"key\":\"text\",\"params\":{\"text\":\"BRB\",\"colors\":[\"9945ff\"]}}"));
  assert(currentModeIs(mode_text) && !strcmp(scrollText, "BRB"));
  setMode((uint8_t)modeIndex("rainbow"));
  session::onDisconnected(g_millis);
  run(21000);
  assert(currentModeIs(mode_text));
  // Bad idle -> demo
  session::onConnected(g_millis);
  sendT(helloAck(false, 40, 0, "{\"key\":\"calibrate\"}"));
  assert(currentModeIs(mode_demo) && !strcmp(session::idleKey(), "demo"));
  // 45 s of server silence -> close; pings count as traffic.
  closes = 0;
  run(44000);
  session::onActivity(g_millis); // a ping
  run(44000);
  assert(closes == 0);
  run(1500);
  assert(closes == 1);
  // Regression (real hardware, link task clock): activity stamped by another
  // thread a few ms AHEAD of the main loop's `now` must not trip the 45 s
  // silence watchdog through unsigned wrap. Also across the 2^32 wrap.
  resetSession();
  closes = 0;
  const uint32_t sc0 = session::diag().silenceCloses;
  // Exactly the order of panellink::loop(): onConnected(now) first, THEN
  // onActivity(stamp) with the link task's stamp a few ms ahead of `now`.
  for (int c = 0; c < 20; c++) {
    session::onDisconnected(g_millis);
    session::onConnected(g_millis);
    session::onActivity(g_millis + 7);
    session::tick(g_millis);
    sendT(helloAck());
    session::onActivity(g_millis + 3);
    g_millis += 50;
    session::tick(g_millis);
  }
  assert(closes == 0 && session::diag().silenceCloses == sc0);
  g_millis = 0xFFFFFFFFu - 20000; // 20 s before the millis() wrap
  session::onDisconnected(g_millis);
  session::onConnected(g_millis);
  session::onText(helloAck().data(), helloAck().size(), g_millis);
  for (int i = 0; i < 4000; i++) { // 40 s: crosses the wrap
    g_millis += 10;
    if (i % 100 == 0) session::onActivity(g_millis);
    session::tick(g_millis);
  }
  assert(closes == 0 && session::connected() && session::helloAcked());
  closes = 0;
  run(46000);
  assert(closes >= 1 && lastWhy == "45 s silence" && session::diag().silenceCloses > sc0);
  assert(session::diag().helloAcks >= 1 && session::diag().helloSent >= 2);
  printf("silence watchdog: future-stamped activity and the 2^32 millis wrap do not close the "
         "link; real silence does: ok\n");
  printf("session timers: durationMs fallback, hold, 20 s fail-safe (once, local choice sticks), "
         "idle params, "
         "bad idle -> demo, 45 s silence watchdog: ok\n");

  // Reconnect: a closed session reconnects (hello again), seq restarts at 1.
  resetSession();
  connect();
  bin(frame(5, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 1, 1, 1)));
  assert(session::lastSeq() == 5);
  session::onDisconnected(g_millis);
  clearOut();
  session::onConnected(g_millis);
  JsonDocument h;
  assert(lastOf("hello", h));
  sendT(helloAck());
  assert(session::lastSeq() == 0);
  bin(frame(1, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 2, 2, 2)));
  run(300);
  assert(acked(1) && currentModeIs(mode_remote));
  // Backoff + 60 s after a 401.
  session::onAuthRejected();
  assert(session::nextReconnectDelayMs(0.5) == panel::AUTH_RETRY_MS);
  const uint32_t d1 = session::nextReconnectDelayMs(0.5);
  assert(d1 >= 800 && d1 <= 1200);
  printf("session reconnect: hello re-sent, lastSeq reset on hello_ack, 401 -> 60 s, then 1 s "
         "backoff: ok\n");

  // Kill persistence across a reboot: dark at boot (link configured), hello_ack.killed authoritative.
  resetSession(true);
  assert(session::killed());
  session::setLinkEnabled(false, g_millis);
  assert(!session::killed()); // link removed locally -> never bricked
  session::setLinkEnabled(true, g_millis);
  run(30000);
  assert(session::killed()); // fail-safe does not un-kill
  session::onConnected(g_millis);
  sendT(helloAck(true));
  assert(session::killed());
  clearOut();
  run(15100);
  JsonDocument hb;
  assert(lastOf("hb", hb) && (hb["killed"] | false) == true && (hb["brightness"] | 9) == 0);
  session::onDisconnected(g_millis);
  session::onConnected(g_millis);
  persisted.clear();
  sendT(helloAck(false));
  assert(!session::killed() && persisted.size() == 1 && !persisted[0]);
  printf("kill persistence: dark at boot, survives fail-safe, hb.killed=true, "
         "hello_ack.killed=false clears: ok\n");

  // Managed policy flags.
  resetSession();
  assert(!session::managed());
  connect();
  assert(session::managed());
  session::releaseManaged(true);
  assert(!session::managed() && session::released());
  session::onDisconnected(g_millis);
  connect();
  assert(session::managed()); // released only until reconnect
  printf("managed policy: on after hello_ack, managed=0 releases until reconnect: ok\n");
}

static void testSessionReportsSoak() {
  using namespace rt;
  // idle scenario: reportFps 5 while a device-side mode runs; none in remote mode.
  resetSession();
  connect(false, 5);
  clearOut();
  run(4000);
  const size_t n = bins.size();
  assert(n >= 18 && n <= 21);
  panel::FrameHeader h;
  bool ok;
  for (auto &b : bins) {
    assert(panel::decodeFrame(b.data(), b.size(), h, ok, nullptr) == panel::NACK_NONE);
    assert(h.type == panel::BIN_FRAME_REPORT && h.flags == panel::FLAG_LOCAL && h.w == WIDTH &&
           h.h == HEIGHT && h.durationMs == 0);
  }
  assert(memcmp(bins.back().data() + 12, intendedRgb, NUM_LEDS * 3) == 0);
  bin(frame(1, WIDTH, HEIGHT, 0, fill(WIDTH, HEIGHT, 5, 5, 5)));
  clearOut();
  run(2000);
  assert(bins.empty());
  printf("FRAME_REPORT: %zu reports in 4 s at reportFps=5 (LOCAL flag, intended colors), none "
         "while streaming: ok\n",
         n);

  // soak: 10 fps for 10 simulated minutes; last ack within 2 of last seq.
  resetSession();
  connect();
  const uint32_t drops0 = session::drops();
  uint32_t seq = 0;
  for (int i = 0; i < 6000; i++) {
    std::vector<uint8_t> rgb(NUM_LEDS * 3);
    for (int k = 0; k < NUM_LEDS; k++)
      rgb[k * 3] = (uint8_t)(i * 7 + k * 3), rgb[k * 3 + 1] = (uint8_t)(i * 3),
              rgb[k * 3 + 2] = (uint8_t)(k * 11);
    bin(frame(++seq, WIDTH, HEIGHT, 0, rgb));
    run(100);
  }
  run(1000);
  JsonDocument a;
  assert(lastOf("ack", a));
  const uint32_t lastAck = a["seq"] | 0u;
  printf("  soak: last ack %u, seq %u, drops +%u\n", (unsigned)lastAck, (unsigned)seq,
         (unsigned)(session::drops() - drops0));
  assert(lastAck + 2 >= seq && session::drops() == drops0);
  printf("soak: 6000 frames @10 fps (10 min sim), last ack seq %u of %u, drops 0, %d acks (<= "
         "4/s): ok\n",
         (unsigned)lastAck, (unsigned)seq, countOf("ack"));
  assert(countOf("ack") <= 6000 / 2 + 10);
  // leave a clean state for anything after us
  session::setLinkEnabled(false, g_millis);
  setRemoteBrightnessCap(255);
  setBrightnessClamped(DEFAULT_BRIGHTNESS);
  setScrollText(String("Hello"));
  paletteCount = 0;
}

static void remoteTests() {
  testCodec();
  testRemoteLayout();
  testSessionSmokeFaults();
  testSessionTimers();
  testSessionReportsSoak();
}
