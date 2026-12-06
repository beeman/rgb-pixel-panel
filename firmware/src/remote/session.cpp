#include "session.h"
#include <ArduinoJson.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/display.h"
#include "../core/state.h"
#include "../modes/colors/text.h"
#include "../modes/registry.h"
#include "../modes/tools/remote.h"
#include "../show/show.h"
#include "codec.h"

namespace session {
namespace {

IO io{};
DeviceInfo dev{"", "", ""};

bool enabled = false;
bool isConnected = false;
bool acked = false; // hello_ack received on this connection
bool isKilled = false;
bool isReleased = false;
uint32_t seqLast = 0;
uint32_t dropCount = 0;
uint32_t applied = 0;
uint8_t hbSeconds = 15;
uint8_t fpsReport = 0;
uint32_t lastRxAt = 0;
uint32_t lastHbAt = 0;
uint32_t lastReportAt = 0;
bool frameAckPending = false;
uint32_t lastFrameAckAt = 0;
uint32_t frameExpiresAt = 0; // durationMs fallback (0 = hold)
bool frameExpiring = false;
uint32_t downSince = 0;
bool failsafeDone = false;
bool authWait = false;
panel::Backoff backoff;
char errText[64] = "";
Diag dg{};
int32_t since(uint32_t now, uint32_t t) {
  return (int32_t)(now - t);
} // wrap-safe, may be negative

// Last idle from hello_ack (copied: the JSON document is gone afterwards).
char idleKeyBuf[16] = "demo";
bool idleHasText = false, idleHasColors = false, idleHasBright = false;
char idleText[panel::MAX_TEXT_LEN + 1] = "";
char idleColors[panel::MAX_PARAM_COLORS][7];
uint8_t idleColorCount = 0;
uint8_t idleBright = 0;

char out[1400]; // outgoing JSON (hello is the biggest, ~700 B)
uint8_t report[panel::FRAME_HEADER_BYTES + NUM_LEDS * 3];

void sendJson(const JsonDocument &doc) {
  const size_t n = serializeJson(doc, out, sizeof(out));
  if (n > 0 && n < sizeof(out) && io.sendText) io.sendText(out, n);
}

void sendAck(uint32_t seq) {
  const int n = dropCount
                    ? snprintf(out, sizeof(out), "{\"t\":\"ack\",\"seq\":%lu,\"drops\":%lu}",
                               (unsigned long)seq, (unsigned long)dropCount)
                    : snprintf(out, sizeof(out), "{\"t\":\"ack\",\"seq\":%lu}", (unsigned long)seq);
  if (io.sendText) io.sendText(out, n);
}

void sendNack(uint32_t seq, panel::NackCode code, const char *msg) {
  dg.nacksSent++;
  JsonDocument d;
  d["t"] = "nack";
  d["seq"] = seq;
  d["code"] = panel::nackName(code);
  if (msg) d["msg"] = msg;
  sendJson(d);
}

void sendError(const char *code) {
  const int n = snprintf(out, sizeof(out), "{\"t\":\"error\",\"code\":\"%s\"}", code);
  if (io.sendText) io.sendText(out, n);
}

void setErr(const char *s) {
  snprintf(errText, sizeof(errText), "%s", s ? s : "");
  dg.lastErrorAt = millis() ? millis() : 1;
}

int brightnessLimit() {
  return remoteBrightnessCap < MAX_BRIGHTNESS ? remoteBrightnessCap : MAX_BRIGHTNESS;
}

void setKilled(bool k) {
  if (k == isKilled) return;
  isKilled = k;
  if (io.persistKilled) io.persistKilled(k);
  Serial.println(k ? "Remote: KILLED (panel blank until resume)" : "Remote: resumed");
}

uint32_t hexColor(const char *s) {
  return (uint32_t)strtoul(s, nullptr, 16);
}

// Validated params -> state. Colors replace the palette, text the scroll text.
void applyParams(const panel::ModeParams &p) {
  if (p.hasColors) {
    paletteCount = 0;
    for (uint8_t i = 0; i < p.colorCount && i < MAX_COLORS; i++)
      palette[paletteCount++] = hexColor(p.colors[i]);
  }
  if (p.hasText) {
    char t[panel::MAX_TEXT_LEN + 1];
    const size_t n = p.textLen < panel::MAX_TEXT_LEN ? p.textLen : panel::MAX_TEXT_LEN;
    memcpy(t, p.text, n);
    t[n] = '\0';
    setScrollText(String(t));
  }
  if (p.hasBrightness) setBrightnessClamped((int)p.brightness);
}

// While a show runs nothing from the backend may change the panel; "off" is
// the one exception because it is how a kill ("blank") ends the show.
void switchTo(const char *key) {
  if (show::busy() && strcmp(key, "off") != 0) return;
  const int i = modeIndex(key);
  if (i >= 0) setMode((uint8_t)i);
}

void applyIdle() {
  frameExpiring = false;
  if (show::busy()) return; // fail-safe / resume must not cut into a recording
  panel::ModeParams p;
  p.hasText = idleHasText;
  p.text = idleText;
  p.textLen = strlen(idleText);
  p.hasColors = idleHasColors;
  p.colorCount = idleColorCount;
  for (uint8_t i = 0; i < idleColorCount; i++) p.colors[i] = idleColors[i];
  p.hasBrightness = idleHasBright;
  p.brightness = idleBright;
  if (!panel::validateModeParams(p, panel::MAX_TEXT_LEN, brightnessLimit())) applyParams(p);
  switchTo(idleKeyBuf);
}

// Reads params{} into p. false if params is present but not an object.
bool readParams(JsonVariantConst v, panel::ModeParams &p) {
  if (v.isNull()) return true;
  if (!v.is<JsonObjectConst>()) return false;
  JsonVariantConst t = v["text"];
  if (!t.isNull()) {
    p.hasText = true;
    p.textIsString = t.is<const char *>();
    if (p.textIsString) {
      p.text = t.as<const char *>();
      p.textLen = strlen(p.text);
    }
  }
  JsonVariantConst c = v["colors"];
  if (!c.isNull()) {
    p.hasColors = true;
    p.colorsIsArray = c.is<JsonArrayConst>();
    if (p.colorsIsArray) {
      JsonArrayConst a = c.as<JsonArrayConst>();
      p.colorCount = a.size() > 255 ? 255 : (uint8_t)a.size();
      uint8_t i = 0;
      for (JsonVariantConst e : a) {
        if (i >= 8) break;
        p.colors[i++] = e.is<const char *>() ? e.as<const char *>() : nullptr;
      }
    }
  }
  JsonVariantConst b = v["brightness"];
  if (!b.isNull()) {
    p.hasBrightness = true;
    p.brightnessIsNumber = b.is<double>() && !b.is<bool>();
    if (p.brightnessIsNumber) p.brightness = b.as<double>();
  }
  return true;
}

void onHelloAck(JsonDocument &d, uint32_t now) {
  if ((d["v"] | 0) != panel::PROTOCOL_VERSION) {
    setErr("hello_ack: unsupported version");
    dg.versionRejects++;
    authWait = true;
    if (io.closeLink) io.closeLink("hello_ack unsupported version");
    return;
  }
  acked = true;
  dg.helloAcks++;
  dg.ackedAt = now ? now : 1;
  seqLast = 0;
  failsafeDone = false;
  isReleased = false; // a new session takes local control back
  backoff.connected(now);
  int hb = d["hbSec"] | 15;
  hbSeconds = (uint8_t)(hb < 5 ? 5 : hb > 120 ? 120 : hb);
  int fps = d["reportFps"] | 0;
  fpsReport = (uint8_t)(fps < 0 ? 0 : fps > 10 ? 10 : fps);
  int cap = d["brightnessCap"] | (int)MAX_BRIGHTNESS;
  setRemoteBrightnessCap((uint8_t)(cap < 0 ? 0 : cap > MAX_BRIGHTNESS ? MAX_BRIGHTNESS : cap));
  // idle: allowlisted + existing key, valid params; anything else -> demo.
  const char *ik = d["idle"]["key"] | "demo";
  panel::ModeParams ip;
  const bool idleOk = panel::isRemoteMode(ik) && strcmp(ik, "remote") != 0 && modeIndex(ik) >= 0 &&
                      readParams(d["idle"]["params"], ip) &&
                      !panel::validateModeParams(ip, panel::MAX_TEXT_LEN, brightnessLimit());
  snprintf(idleKeyBuf, sizeof(idleKeyBuf), "%s", idleOk ? ik : "demo");
  idleHasText = idleOk && ip.hasText;
  idleHasColors = idleOk && ip.hasColors;
  idleHasBright = idleOk && ip.hasBrightness;
  if (idleHasText) snprintf(idleText, sizeof(idleText), "%.*s", (int)ip.textLen, ip.text);
  idleColorCount = idleHasColors ? ip.colorCount : 0;
  for (uint8_t i = 0; i < idleColorCount; i++) snprintf(idleColors[i], 7, "%s", ip.colors[i]);
  idleBright = idleHasBright ? (uint8_t)ip.brightness : 0;
  // Clock fallback when NTP has nothing (optional per spec).
  const double ms = d["serverTimeMs"] | 0.0;
  if (ms > 1.7e12 && io.setClock) io.setClock((uint32_t)(ms / 1000.0));
  setKilled(d["killed"] | false); // authoritative
  lastHbAt = now;
  lastReportAt = now;
  frameAckPending = false;
  if (!isKilled) applyIdle();
  Serial.print("Remote: session up, idle=");
  Serial.println(idleKeyBuf);
}

void onCommand(JsonDocument &d, const char *t, uint32_t now) {
  JsonVariant sv = d["seq"];
  if (!sv.is<uint32_t>() || sv.as<uint32_t>() == 0) {
    sendNack(0, panel::NACK_BAD_PARAMS, "missing seq");
    return;
  }
  const uint32_t seq = sv.as<uint32_t>();
  if (seq <= seqLast) {
    sendNack(seq, panel::NACK_STALE_SEQ, nullptr);
    return;
  }
  if (strcmp(t, "mode") == 0) {
    if (isKilled) return sendNack(seq, panel::NACK_KILLED, nullptr);
    if (show::busy()) { // panel.v1 has no "busy" code: refuse with bad_mode and say why
      show::noteRemoteDrop();
      return sendNack(seq, panel::NACK_BAD_MODE, "busy: show running");
    }
    const char *key = d["key"] | "";
    if (!panel::isRemoteMode(key) || modeIndex(key) < 0)
      return sendNack(seq, panel::NACK_BAD_MODE, nullptr);
    panel::ModeParams p;
    if (!readParams(d["params"], p)) return sendNack(seq, panel::NACK_BAD_PARAMS, "params");
    const char *err = panel::validateModeParams(p, panel::MAX_TEXT_LEN, brightnessLimit());
    if (err) return sendNack(seq, panel::NACK_BAD_PARAMS, err);
    applyParams(p);
    frameExpiring = false;
    switchTo(key);
  } else if (strcmp(t, "blank") == 0) {
    setKilled(true);
    frameExpiring = false;
    switchTo("off"); // leaves remote; loop() keeps the panel dark while killed
  } else if (strcmp(t, "resume") == 0) {
    setKilled(false);
    seqLast = seq; // applyIdle below must not see an old seq
    applyIdle();
  } else { // config
    JsonVariant c = d["brightnessCap"], f = d["reportFps"];
    if ((!c.isNull() && !c.is<int>()) || (!f.isNull() && !f.is<int>()))
      return sendNack(seq, panel::NACK_BAD_PARAMS, "config");
    if (!c.isNull()) {
      const int cap = c.as<int>();
      setRemoteBrightnessCap((uint8_t)(cap < 0 ? 0 : cap > MAX_BRIGHTNESS ? MAX_BRIGHTNESS : cap));
    }
    if (!f.isNull()) {
      const int fps = f.as<int>();
      fpsReport = (uint8_t)(fps < 0 ? 0 : fps > 10 ? 10 : fps);
    }
  }
  seqLast = seq;
  applied++;
  dg.commands++;
  frameAckPending = false; // this ack covers any pending frame ack (seq is higher)
  lastFrameAckAt = now;
  sendAck(seq);
}

} // namespace

void begin(const IO &i, const DeviceInfo &d, bool killedAtBoot, bool linkOn, uint32_t now) {
  io = i;
  dev = d;
  isKilled = killedAtBoot;
  enabled = linkOn;
  downSince = now;
  failsafeDone = false;
}

void setLinkEnabled(bool on, uint32_t now) {
  if (on && !enabled) {
    downSince = now;
    failsafeDone = false;
  }
  enabled = on;
  if (!on) {
    isConnected = acked = false;
    setRemoteBrightnessCap(255);
  }
}

void onConnected(uint32_t now) {
  isConnected = true;
  acked = false;
  lastRxAt = now; // fresh connection: reset, may go backwards
  authWait = false;
  dg.helloSent++;
  Serial.println("Remote: connected, sending hello");
  JsonDocument d;
  d["t"] = "hello";
  d["v"] = panel::PROTOCOL_VERSION;
  d["deviceId"] = dev.deviceId;
  d["fw"] = dev.fw;
  d["grid"]["w"] = WIDTH;
  d["grid"]["h"] = HEIGHT;
  d["fmts"].add("rgb888");
  d["maxBrightness"] = MAX_BRIGHTNESS;
  d["brightness"] = effectiveBrightness();
  JsonArray m = d["modes"].to<JsonArray>();
  for (uint8_t k = 0; k < modeCount(); k++) m.add(modeAt(k)->key);
  d["limits"]["maxFrameFps"] = panel::MAX_FRAME_FPS;
  d["limits"]["maxTextLen"] = panel::MAX_TEXT_LEN;
  d["boot"]["reason"] = dev.bootReason;
  d["boot"]["uptimeS"] = now / 1000;
  d["rssi"] = io.rssi ? io.rssi() : 0;
  sendJson(d);
}

void onDisconnected(uint32_t now) {
  if (isConnected) Serial.println("Remote: disconnected");
  if (isConnected || acked) {
    downSince = now;
    failsafeDone = false;
  }
  isConnected = acked = false;
  frameAckPending = false;
  backoff.disconnected(now);
}

void onActivity(uint32_t at) {
  if (since(at, lastRxAt) > 0) lastRxAt = at; // only ever moves forward
}
void onAuthRejected() {
  authWait = true;
  setErr("unauthorized (HTTP 401): check DEVICE_TOKEN");
}
void addDrops(uint32_t n) {
  dropCount += n;
}

uint32_t nextReconnectDelayMs(double rnd01) {
  if (authWait) {
    authWait = false;
    backoff.reset();
    return panel::AUTH_RETRY_MS;
  }
  return backoff.next(rnd01);
}

void onText(const char *s, size_t n, uint32_t now) {
  onActivity(now);
  JsonDocument d;
  if (deserializeJson(d, s, n)) {
    dg.jsonErrors++;
    sendError("bad_json");
    return;
  }
  const char *t = d["t"] | "";
  if (strcmp(t, "hello_ack") == 0) return onHelloAck(d, now);
  if (strcmp(t, "error") == 0) {
    const char *code = d["code"] | "error";
    setErr(code);
    Serial.print("Remote: backend error: ");
    Serial.println(code);
    if (strcmp(code, "bad_version") == 0 || strcmp(code, "unauthorized") == 0) authWait = true;
    return;
  }
  const bool isCmd = strcmp(t, "mode") == 0 || strcmp(t, "blank") == 0 ||
                     strcmp(t, "resume") == 0 || strcmp(t, "config") == 0;
  if (!isCmd) {
    sendError("unknown_type");
    return;
  }
  if (!acked) return; // never apply a command before hello_ack
  onCommand(d, t, now);
}

void onBinary(const uint8_t *b, size_t n, uint32_t now) {
  onActivity(now);
  panel::FrameHeader h;
  bool seqOk;
  const char *msg = nullptr;
  const panel::NackCode code = panel::decodeFrame(b, n, h, seqOk, &msg);
  if (!acked) { // before hello_ack: nothing is applied
    dropCount++;
    return;
  }
  if (code != panel::NACK_NONE) return sendNack(seqOk ? h.seq : seqLast, code, msg);
  if (h.type != panel::BIN_FRAME) return sendNack(h.seq, panel::NACK_BAD_FRAME, "not a FRAME");
  if (h.w != WIDTH || h.h != HEIGHT) return sendNack(h.seq, panel::NACK_BAD_GRID, nullptr);
  if (h.seq <= seqLast) { // stale: drop silently, count
    dropCount++;
    return;
  }
  if (isKilled) return sendNack(h.seq, panel::NACK_KILLED, nullptr);
  if (show::busy()) { // keep the link alive, ignore the pixels (counted like other drops)
    dropCount++;
    show::noteRemoteDrop();
    return;
  }
  remotemode::setFrame(b + panel::FRAME_HEADER_BYTES);
  if (!currentModeIs(mode_remote)) switchTo("remote");
  frameExpiring = h.durationMs > 0;
  frameExpiresAt = now + h.durationMs;
  seqLast = h.seq;
  applied++;
  frameAckPending = true;
}

void tick(uint32_t now) {
  if (!enabled) return;
  if (isConnected && acked) {
    if (frameAckPending && now - lastFrameAckAt >= FRAME_ACK_EVERY_MS) {
      frameAckPending = false;
      lastFrameAckAt = now;
      sendAck(seqLast);
    }
    if (frameExpiring && (int32_t)(now - frameExpiresAt) >= 0) {
      frameExpiring = false;
      if (currentModeIs(mode_remote) && !isKilled) applyIdle();
    }
    if (now - lastHbAt >= (uint32_t)hbSeconds * 1000) {
      lastHbAt = now;
      JsonDocument d;
      d["t"] = "hb";
      d["up"] = now / 1000;
      d["rssi"] = io.rssi ? io.rssi() : 0;
      d["heap"] = io.freeHeap ? io.freeHeap() : 0;
      d["ma"] = panelMa;
      d["mode"] = currentModePtr()->key;
      d["killed"] = isKilled;
      d["brightness"] = isKilled ? 0 : effectiveBrightness();
      d["seq"] = seqLast;
      sendJson(d);
    }
    if (fpsReport && !isKilled && !currentModeIs(mode_remote) &&
        now - lastReportAt >= 1000u / fpsReport) {
      lastReportAt = now;
      panel::FrameHeader h{panel::BIN_FRAME_REPORT,
                           panel::PROTOCOL_VERSION,
                           panel::FLAG_LOCAL,
                           seqLast,
                           WIDTH,
                           HEIGHT,
                           panel::FMT_RGB888,
                           0};
      panel::encodeFrameHeader(h, report);
      memcpy(report + panel::FRAME_HEADER_BYTES, intendedRgb, sizeof(intendedRgb));
      if (io.sendBinary) io.sendBinary(report, sizeof(report));
    }
  }
  if (isConnected && since(now, lastRxAt) >= (int32_t)SILENCE_MS) {
    Serial.println("Remote: 45 s without server traffic, reconnecting");
    dg.silenceCloses++;
    lastRxAt = now;
    if (io.closeLink) io.closeLink("45 s silence");
  }
  // Fail-safe: no live session for 20 s -> idle mode (once per outage).
  if (!(isConnected && acked) && !failsafeDone && now - downSince >= FAILSAFE_MS) {
    failsafeDone = true;
    if (!isKilled) {
      Serial.print("Remote: backend unreachable for 20 s, idle mode ");
      Serial.println(idleKeyBuf);
      applyIdle();
    }
  }
}

bool linkEnabled() {
  return enabled;
}
bool connected() {
  return isConnected;
}
bool helloAcked() {
  return acked;
}
// A persisted kill only blanks the panel while the link is configured, so
// removing the backend URL (local escape) can never brick the display.
bool killed() {
  return isKilled && enabled;
}
bool managed() {
  return REMOTE_MANAGED_POLICY && isConnected && acked && !isReleased;
}
void releaseManaged(bool r) {
  isReleased = r;
}
bool released() {
  return isReleased;
}
uint32_t lastSeq() {
  return seqLast;
}
uint32_t drops() {
  return dropCount;
}
uint8_t reportFps() {
  return fpsReport;
}
uint8_t hbSec() {
  return hbSeconds;
}
const char *idleKey() {
  return idleKeyBuf;
}
const char *lastError() {
  return errText;
}
uint32_t framesApplied() {
  return applied;
}
Diag diag() {
  Diag d = dg;
  d.lastRxAt = lastRxAt;
  return d;
}
} // namespace session
