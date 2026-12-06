#include "api.h"
#include "../core/display.h"
#include "../core/state.h"
#include "../demo/demo.h"
#include "../modes/ambient/clock.h"
#include "../modes/colors/text.h"
#include "../modes/registry.h"
#include "../net/network.h"
#include "../net/ntp.h"
#include "../remote/link.h"
#include "../remote/session.h"
#include "../show/show.h"
#include "server.h"

static String jsonEscape(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    const char c = s[i];
    if (c == '"' || c == '\\') {
      o += '\\';
      o += c;
    } else if ((uint8_t)c >= 0x20) {
      o += c;
    }
  }
  return o;
}

static String hex6(uint32_t c) {
  char b[7];
  snprintf(b, sizeof(b), "%06x", (unsigned)(c & 0xFFFFFF));
  return String(b);
}

String stateJson() {
  const Mode *m = currentModePtr();
  const Mode *sub = demo::currentSubMode();
  String j = "{\"mode\":\"";
  j += m->key;
  j += "\",\"modeLabel\":\"";
  j += m->label;
  j += "\",\"colors\":[";
  for (uint8_t i = 0; i < paletteCount; i++) {
    if (i) j += ',';
    j += '"';
    j += hex6(palette[i]);
    j += '"';
  }
  j += "],\"brightness\":";
  j += brightness;
  j += ",\"maxBrightness\":";
  j += MAX_BRIGHTNESS;
  j += ",\"text\":\"";
  j += jsonEscape(String(scrollText));
  j += "\",\"serpentine\":";
  j += layoutSerpentine ? 1 : 0;
  j += ",\"rotate\":";
  j += layoutRotate;
  j += ",\"flipx\":";
  j += layoutFlipX ? 1 : 0;
  j += ",\"colmajor\":";
  j += layoutColMajor ? 1 : 0;
  j += ",\"demoSeconds\":";
  j += demoSeconds;
  j += ",\"demoMode\":\"";
  j += sub ? sub->key : "";
  j += "\",\"demoLabel\":\"";
  j += sub ? sub->label : "";
  j += "\",\"timeSynced\":";
  j += clockmode::timeValid() ? "true" : "false";
  j += ",\"net\":\"";
  j += apMode ? "ap" : "sta";
  j += "\",\"ssid\":\"";
  j += jsonEscape(netSsid());
  j += "\",\"ip\":\"";
  j += netIp();
  j += "\",\"uptime\":";
  j += millis() / 1000;
  // Additive: backend link (panel.v1).
  j += ",\"remote\":{\"enabled\":";
  j += panellink::configured() ? "true" : "false";
  j += ",\"connected\":";
  j += session::connected() && session::helloAcked() ? "true" : "false";
  j += ",\"managed\":";
  j += session::managed() ? "true" : "false";
  j += ",\"killed\":";
  j += session::killed() ? "true" : "false";
  j += ",\"lastSeq\":";
  j += session::lastSeq();
  j += ",\"drops\":";
  j += session::drops();
  j += ",\"status\":\"";
  j += panellink::status();
  j += "\",\"url\":\"";
  j += jsonEscape(String(panellink::effectiveUrl()));
  j += "\",\"deviceId\":\"";
  j += jsonEscape(panellink::deviceId());
  j += "\",\"policy\":";
  j += REMOTE_MANAGED_POLICY ? "true" : "false";
  j += ",\"released\":";
  j += session::released() ? "true" : "false";
  j += ",\"idle\":\"";
  j += session::idleKey();
  j += "\",\"error\":\"";
  j += jsonEscape(String(session::lastError()));
  // Diagnostics: why is the link not up? Ages are seconds (-1 = never).
  const panellink::Stats ls = panellink::stats();
  const session::Diag sd = session::diag();
  const uint32_t nowMs = millis();
  auto ago = [&](uint32_t t) -> long { return t ? (long)((nowMs - t) / 1000) : -1L; };
  j += "\",\"diag\":{\"connects\":";
  j += ls.connects;
  j += ",\"connectFails\":";
  j += ls.connectFails;
  j += ",\"disconnects\":";
  j += ls.disconnects;
  j += ",\"helloSent\":";
  j += sd.helloSent;
  j += ",\"helloAcks\":";
  j += sd.helloAcks;
  j += ",\"commands\":";
  j += sd.commands;
  j += ",\"nacksSent\":";
  j += sd.nacksSent;
  j += ",\"jsonErrors\":";
  j += sd.jsonErrors;
  j += ",\"protoMismatch\":";
  j += ls.protoMismatch;
  j += ",\"versionRejects\":";
  j += sd.versionRejects;
  j += ",\"silenceCloses\":";
  j += sd.silenceCloses;
  j += ",\"wsErrors\":";
  j += ls.wsErrors;
  j += ",\"textRx\":";
  j += ls.textRx;
  j += ",\"binRx\":";
  j += ls.binRx;
  j += ",\"inDrops\":";
  j += ls.inDrops;
  j += ",\"outDrops\":";
  j += ls.outDrops;
  j += ",\"lastDisconnect\":\"";
  j += jsonEscape(String(ls.lastDisconnect));
  j += "\",\"lastDisconnectAgoS\":";
  j += ago(ls.lastDisconnectAt);
  j += ",\"lastCloseCause\":\"";
  j += jsonEscape(String(ls.lastCloseCause));
  j += "\",\"lastCloseAgoS\":";
  j += ago(ls.lastCloseAt);
  j += ",\"serverProto\":\"";
  j += jsonEscape(String(ls.serverProto));
  j += "\",\"errorAgoS\":";
  j += ago(sd.lastErrorAt);
  j += ",\"lastRxAgoS\":";
  j += session::connected() ? ago(sd.lastRxAt) : -1L;
  j += ",\"upS\":";
  j += ls.connectedAt ? (long)((nowMs - ls.connectedAt) / 1000) : -1L;
  j += ",\"helloAckAgoS\":";
  j += session::helloAcked() ? ago(sd.ackedAt) : -1L;
  j += "}}";
  // Additive: show mode progress (see src/show).
  const show::Status ss = show::status();
  j += ",\"show\":{\"state\":\"";
  j += ss.state == show::RUNNING ? "running" : ss.state == show::DONE ? "done" : "idle";
  j += "\",\"script\":\"";
  j += show::scriptName(ss.script);
  j += "\",\"last\":\"";
  j += show::scriptName(show::lastScript());
  j += "\",\"step\":";
  j += ss.step;
  j += ",\"steps\":";
  j += ss.steps;
  j += ",\"label\":\"";
  j += jsonEscape(String(ss.label));
  j += "\",\"elapsedMs\":";
  j += ss.elapsedMs;
  j += ",\"totalMs\":";
  j += ss.totalMs;
  j += ",\"remoteDrops\":";
  j += show::droppedRemote();
  j += "}}";
  return j;
}

// GET /api/show: both scripts (custom or built-in), the last-used script and
// the measured timeline of the latest run (start, length in ms per step).
//   {"last":"social","state":"idle","limits":{"maxSteps":40,"maxJson":3000},
//    "scripts":{"social":{"custom":false,"script":{...}},"full":{...}},
//    "run":{"script":"social","state":"done","steps":[[0,2013],[2013,5016],..]}}
String showJson() {
  static char buf[show::MAX_JSON + 1];
  String j;
  j.reserve(2 * show::MAX_JSON + 600);
  j = "{\"last\":\"";
  j += show::scriptName(show::lastScript());
  j += "\",\"state\":\"";
  const show::Status ss = show::status();
  j += ss.state == show::RUNNING ? "running" : ss.state == show::DONE ? "done" : "idle";
  j += "\",\"limits\":{\"maxSteps\":";
  j += show::MAX_STEPS;
  j += ",\"maxJson\":";
  j += show::MAX_JSON;
  j += "},\"scripts\":{";
  for (uint8_t id = 0; id < show::SCRIPT_COUNT; id++) {
    if (id) j += ',';
    j += '"';
    j += show::scriptName(id);
    j += "\":{\"custom\":";
    j += show::isCustom(id) ? "true" : "false";
    j += ",\"script\":";
    show::scriptJson(id, buf, sizeof(buf));
    j += buf;
    j += '}';
  }
  j += "},\"run\":{\"script\":\"";
  j += show::scriptName(show::runScript());
  j += "\",\"state\":\"";
  const show::State rs = show::runState();
  j += rs == show::RUNNING ? "running" : rs == show::DONE ? "done" : "idle";
  j += "\",\"steps\":[";
  for (uint8_t i = 0; i < show::runSteps(); i++) {
    const show::StepRun r = show::runStep(i);
    if (i) j += ',';
    j += '[';
    j += r.startMs;
    j += ',';
    j += r.durMs;
    j += ']';
  }
  j += "]}}";
  return j;
}

// {"groups":[{"name":"Colors","modes":[{"key":"solid","label":"Solid"},..]},..]}
// Groups in ModeGroup order, modes in MODE_LIST order. The page builds its
// buttons from this, so new modes show up without touching the HTML.
String modesJson() {
  String j = "{\"groups\":[";
  bool firstGroup = true;
  for (uint8_t g = 0; g < GROUP_COUNT; g++) {
    bool any = false;
    for (uint8_t i = 0; i < modeCount(); i++) {
      const Mode *m = modeAt(i);
      if (m->group != g) continue;
      if (!any) {
        if (!firstGroup) j += ',';
        firstGroup = false;
        j += "{\"name\":\"";
        j += groupName((ModeGroup)g);
        j += "\",\"modes\":[";
      } else {
        j += ',';
      }
      any = true;
      j += "{\"key\":\"";
      j += m->key;
      j += "\",\"label\":\"";
      j += m->label;
      j += "\",\"demo\":";
      j += m->demoEligible ? "true" : "false";
      j += '}';
    }
    if (any) j += "]}";
  }
  j += "]}";
  return j;
}

void sendJson(int code, const String &body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}

static void sendError(const char *msg) {
  sendJson(400, String("{\"error\":\"") + msg + "\"}");
}

static int modeFromName(String n) {
  n.trim();
  n.toLowerCase();
  return modeIndex(n.c_str());
}

// Plain unsigned decimal, at most maxLen digits. -1 if malformed.
static long parseUInt(String s, uint8_t maxLen) {
  s.trim();
  if (s.length() == 0 || s.length() > maxLen) return -1;
  for (size_t i = 0; i < s.length(); i++) {
    if (!isdigit((unsigned char)s[i])) return -1;
  }
  return strtol(s.c_str(), nullptr, 10);
}

static bool parseHex6(String s, uint32_t &out) {
  s.trim();
  if (s.startsWith("#")) s.remove(0, 1);
  if (s.length() != 6) return false;
  for (uint8_t i = 0; i < 6; i++) {
    if (!isxdigit((unsigned char)s[i])) return false;
  }
  out = strtoul(s.c_str(), nullptr, 16);
  return true;
}

// Parses "rrggbb,rrggbb,..." ("none" or empty = clear). Extra colors beyond
// MAX_COLORS are ignored. Returns false on a malformed entry.
static bool parseColors(String list, uint32_t *out, uint8_t &count) {
  list.trim();
  count = 0;
  if (list.length() == 0 || list.equalsIgnoreCase("none")) return true;
  int start = 0;
  while (start <= (int)list.length()) {
    int comma = list.indexOf(',', start);
    if (comma < 0) comma = list.length();
    uint32_t c;
    if (!parseHex6(list.substring(start, comma), c)) return false;
    if (count < MAX_COLORS) out[count++] = c;
    start = comma + 1;
  }
  return true;
}

// GET or POST /api/set?mode=..&color=..&colors=..&brightness=..&text=..
//  - color=rrggbb is shorthand for colors=rrggbb.
//  - text is URL-decoded by WebServer, then clipped to printable ASCII

// GET or POST /api/set?mode=..&color=..&colors=..&brightness=..&text=..
//  - color=rrggbb is shorthand for colors=rrggbb.
//  - text is URL-decoded by WebServer, then clipped to printable ASCII
//    (max 64). Sending text with no mode switches to text mode.
//  - serpentine / flipx / colmajor = 0|1, rotate = 0|90|180|270 set the
//    panel layout (see xy()); they are saved in NVS.
//  - demo=5..300 sets the seconds per demo sub-mode (saved; does not switch
//    to demo by itself; use mode=demo for that).
//  - time=<unix epoch seconds> sets the clock (the page sends this in hotspot
//    mode, where there is no NTP). Ignored once NTP has the time.
//  - If no mode is given but colors are, the mode becomes "solid", except
//    that Sparkle and Text keep their mode and just update the palette.
void handleSet() {
  // Backend link: managed=0|1 releases / re-takes local control while a
  // backend session is live (managed=0 lasts until the next reconnect/reboot).
  if (server.hasArg("managed")) {
    String v = server.arg("managed");
    v.trim();
    if (v == "0" || v.equalsIgnoreCase("false"))
      session::releaseManaged(true);
    else if (v == "1" || v.equalsIgnoreCase("true"))
      session::releaseManaged(false);
    else
      return sendError("managed must be 0 or 1");
  }
  // Show mode (mode=show&script=social|full|stop) is always allowed locally,
  // even while a backend manages the board: starting a recording is the point.
  String modeArg = server.arg("mode");
  modeArg.trim();
  modeArg.toLowerCase();
  const bool wantShow = server.hasArg("mode") && modeArg == "show";
  int showStart = -1;
  bool showStop = false;
  if (server.hasArg("script") && !wantShow) return sendError("script needs mode=show");
  if (wantShow) {
    String sc = server.arg("script");
    sc.trim();
    sc.toLowerCase();
    if (sc == "stop")
      showStop = true;
    else if (sc.length() == 0)
      showStart = show::lastScript();
    else if (show::scriptId(sc.c_str()) >= 0)
      showStart = show::scriptId(sc.c_str());
    else
      return sendError("script must be social, full or stop");
  }
  if (session::managed() &&
      ((server.hasArg("mode") && !wantShow) || server.hasArg("color") || server.hasArg("colors") ||
       server.hasArg("text") || server.hasArg("demo"))) {
    sendJson(409, "{\"error\":\"managed by remote\",\"managed\":true}");
    return;
  }
  if (show::busy() && (server.hasArg("color") || server.hasArg("colors") || server.hasArg("text") ||
                       server.hasArg("demo"))) {
    sendJson(409, "{\"error\":\"show running (stop it first)\",\"show\":true}");
    return;
  }
  int newMode = -1;
  uint32_t newPal[MAX_COLORS];
  uint8_t newCount = 0;
  bool setPal = false;
  bool setText = false;
  int newBright = -1;
  long newDemo = -1;
  long newTime = -1;

  if (server.hasArg("mode") && !wantShow) {
    newMode = modeFromName(server.arg("mode"));
    if (newMode < 0) return sendError("unknown mode");
  }
  if (server.hasArg("colors")) {
    if (!parseColors(server.arg("colors"), newPal, newCount)) {
      return sendError("bad colors (use rrggbb,rrggbb,...)");
    }
    setPal = true;
  } else if (server.hasArg("color")) {
    uint32_t c;
    if (!parseHex6(server.arg("color"), c)) return sendError("bad color (use rrggbb)");
    newPal[0] = c;
    newCount = 1;
    setPal = true;
  }
  if (server.hasArg("brightness")) {
    String b = server.arg("brightness");
    b.trim();
    if (b.length() == 0 || b.length() > 4) return sendError("bad brightness");
    for (size_t i = 0; i < b.length(); i++) {
      if (!isdigit((unsigned char)b[i])) return sendError("bad brightness (0-255)");
    }
    newBright = b.toInt();
  }
  if (server.hasArg("demo")) {
    newDemo = parseUInt(server.arg("demo"), 3);
    if (newDemo < DEMO_MIN_SECONDS || newDemo > DEMO_MAX_SECONDS) {
      return sendError("demo must be 5-300 seconds");
    }
  }
  if (server.hasArg("time")) {
    newTime = parseUInt(server.arg("time"), 10);
    if (newTime < 1700000000L) return sendError("time must be unix epoch seconds");
  }
  // Layout: validate everything first, apply after.
  int newSerp = -1, newFlip = -1, newCol = -1, newRot = -1;
  bool setLayout = false;
  const char *flagNames[3] = {"serpentine", "flipx", "colmajor"};
  int *flagVals[3] = {&newSerp, &newFlip, &newCol};
  for (uint8_t i = 0; i < 3; i++) {
    if (server.hasArg(flagNames[i])) {
      String v = server.arg(flagNames[i]);
      v.trim();
      if (v == "0" || v.equalsIgnoreCase("false"))
        *flagVals[i] = 0;
      else if (v == "1" || v.equalsIgnoreCase("true"))
        *flagVals[i] = 1;
      else
        return sendError("serpentine/flipx/colmajor must be 0 or 1");
      setLayout = true;
    }
  }
  if (server.hasArg("rotate")) {
    String v = server.arg("rotate");
    v.trim();
    if (v == "0")
      newRot = 0;
    else if (v == "90")
      newRot = 90;
    else if (v == "180")
      newRot = 180;
    else if (v == "270")
      newRot = 270;
    else
      return sendError("rotate must be 0, 90, 180 or 270");
    setLayout = true;
  }
  // Backend link (local only): remote_url=ws(s)://... ("" = use BACKEND_URL
  // from secrets.h), remote=0|1 (switch). Saved in NVS.
  String newUrl;
  bool setUrl = false;
  int newRemote = -1;
  if (server.hasArg("remote_url")) {
    newUrl = server.arg("remote_url");
    newUrl.trim();
    if (!panellink::urlValid(newUrl.c_str())) {
      return sendError("remote_url must be ws://host[:port]/path or wss://... (max 128 chars)");
    }
    setUrl = true;
  }
  if (server.hasArg("remote")) {
    String v = server.arg("remote");
    v.trim();
    if (v == "0" || v.equalsIgnoreCase("false"))
      newRemote = 0;
    else if (v == "1" || v.equalsIgnoreCase("true"))
      newRemote = 1;
    else
      return sendError("remote must be 0 or 1");
  }
  if (server.hasArg("text")) {
    setScrollText(server.arg("text"));
    setText = true;
    if (newMode < 0) newMode = modeIndex("text");
  }

  if (setUrl) strlcpy(remoteUrl, newUrl.c_str(), sizeof(remoteUrl));
  if (newRemote >= 0) remoteEnabled = newRemote == 1;
  if (setUrl || newRemote >= 0) panellink::reconfigure();
  if (newSerp >= 0) layoutSerpentine = newSerp;
  if (newFlip >= 0) layoutFlipX = newFlip;
  if (newCol >= 0) layoutColMajor = newCol;
  if (newRot >= 0) layoutRotate = newRot;
  if (setPal) {
    paletteCount = newCount;
    memcpy(palette, newPal, sizeof(uint32_t) * newCount);
  }
  if (newBright >= 0) setBrightnessClamped(newBright);
  if (newDemo >= 0) demoSeconds = (uint16_t)newDemo;
  if (newTime >= 0 && !clockmode::timeValid()) timeSetEpoch((uint32_t)newTime);
  if (showStop) show::stop();
  if (showStart >= 0) show::start((uint8_t)showStart);
  if (newMode >= 0) {
    setMode((uint8_t)newMode);
  } else if (setPal && paletteCount > 0 && !currentModeIs(mode_sparkle) &&
             !currentModeIs(mode_solid) && !currentModeIs(mode_text)) {
    setMode((uint8_t)modeIndex("solid"));
  }
  if (setPal || newBright >= 0 || newMode >= 0 || setText || setLayout || newDemo >= 0 || setUrl ||
      newRemote >= 0) {
    markDirty();
  }
  sendJson(200, stateJson());
}

// GET /api/frame: what the modes are drawing right now, in logical order
// ((0,0) top-left, row-major), as intended colors (before brightness and the
// current limiter). {"w":8,"h":8,"mode":"..","hex":"rrggbb..."}. Black while
// the panel is killed. The page polls it a few times per second.
void handleFrame() {
  String j;
  j.reserve(48 + NUM_LEDS * 6);
  j = "{\"w\":";
  j += WIDTH;
  j += ",\"h\":";
  j += HEIGHT;
  j += ",\"mode\":\"";
  j += currentModePtr()->key;
  j += "\",\"hex\":\"";
  static const char HEX_DIGITS[] = "0123456789abcdef";
  char b[2 * 3 * WIDTH + 1];
  for (uint8_t y = 0; y < HEIGHT; y++) {
    const uint8_t *row = intendedRgb + (uint16_t)y * WIDTH * 3;
    for (uint16_t i = 0; i < (uint16_t)WIDTH * 3; i++) {
      b[2 * i] = HEX_DIGITS[row[i] >> 4];
      b[2 * i + 1] = HEX_DIGITS[row[i] & 15];
    }
    b[2 * 3 * WIDTH] = '\0';
    j += b;
  }
  j += "\"}";
  sendJson(200, j);
}

// POST /api/show?name=social|full   body = the script JSON (validated, stored)
// POST /api/show?name=social&reset=1   back to the built-in script
void handleShowPost() {
  const int id = show::scriptId(server.arg("name").c_str());
  if (id < 0) return sendError("name must be social or full");
  if (server.hasArg("reset")) {
    show::resetScript((uint8_t)id);
    return sendJson(200, showJson());
  }
  const String body = server.arg("plain");
  char err[120];
  if (!show::saveScript((uint8_t)id, body.c_str(), body.length(), err, sizeof(err))) {
    return sendJson(400, String("{\"error\":\"") + jsonEscape(String(err)) + "\"}");
  }
  sendJson(200, showJson());
}
