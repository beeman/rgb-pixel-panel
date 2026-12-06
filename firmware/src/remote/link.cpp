// Transport for panel.v1. A FreeRTOS task on core 0 runs WebSocketsClient::loop()
// so a slow TCP/TLS connect (up to WEBSOCKETS_TCP_TIMEOUT = 5 s) never stalls
// the render loop. The task only moves bytes and events; everything is
// applied on the main loop by session.cpp. Static buffers only: no heap
// allocation per frame on our side.
#include "link.h"
#include <WebSocketsClient.h>
#include <WiFi.h>
#include <esp_system.h>
#include "../core/config.h"
#include "../core/settings.h"
#include "../core/state.h"
#include "../modes/ambient/clock.h"
#include "../net/network.h"
#include "../net/ntp.h"
#include "codec.h"
#include "session.h"

namespace {

// Subclass only to read what the library keeps protected: the server's
// Sec-WebSocket-Protocol echo and the time of the last failed attempt.
class PanelClient : public WebSocketsClient {
public:
  const String &serverProtocol() const { return _client.cProtocol; }
  void clearServerProtocol() { _client.cProtocol = ""; }
  unsigned long lastFailAt() const { return _lastConnectionFail; }
};

constexpr size_t FRAME_BYTES = panel::FRAME_HEADER_BYTES + (size_t)NUM_LEDS * 3;
constexpr uint8_t IN_TEXT_SLOTS = 4;
constexpr size_t IN_TEXT_MAX = 768;
constexpr uint8_t OUT_TEXT_SLOTS = 6;
constexpr size_t OUT_TEXT_MAX = 1400;

PanelClient ws;
panellink::Stats st{}; // see link.h; counters are written under mtx or by one thread each
SemaphoreHandle_t mtx = nullptr;
TaskHandle_t task = nullptr;

// task -> main: one ordered queue for JSON and binary, so seq order is kept.
// A frame arriving right behind a queued frame replaces it (newest wins).
constexpr size_t IN_SLOT_MAX = (FRAME_BYTES + 16) > IN_TEXT_MAX ? (FRAME_BYTES + 16) : IN_TEXT_MAX;
struct InMsg {
  bool binary;
  size_t len;
  uint8_t data[IN_SLOT_MAX + 1];
};
InMsg inQ[IN_TEXT_SLOTS];
uint8_t inHead = 0, inCount = 0;
uint32_t inFrameDrops = 0; // frames replaced or dropped before the main loop saw them
bool evConnected = false, evDisconnected = false, evAuth401 = false;
uint32_t evFailures = 0;
volatile uint32_t lastActivityAt = 0;
volatile bool linkUp = false;
volatile bool tcpBusy = false;

// main -> task
char outText[OUT_TEXT_SLOTS][OUT_TEXT_MAX];
size_t outTextLen[OUT_TEXT_SLOTS];
uint8_t outHead = 0, outCount = 0;
uint8_t outBin[FRAME_BYTES];
bool outBinPending = false;
volatile bool reqClose = false;
volatile bool reqReconfig = false;
volatile uint32_t reqInterval = 0; // 0 = none

// config (main writes before reqReconfig)
const char *cfgBackendUrl = "";
char cfgToken[96] = "";
char cfgId[40] = "";
char cfgHeaders[160] = "";
char taskUrl[REMOTE_URL_MAX + 1] = "";
bool taskEnabled = false;
bool started = false;
bool wsBegun = false;

struct Lock {
  Lock() { xSemaphoreTake(mtx, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(mtx); }
};

volatile const char *closeWhy = nullptr; // set with reqClose

void requestClose(const char *why) {
  closeWhy = why;
  reqClose = true;
}

void onEvent(WStype_t type, uint8_t *payload, size_t len) {
  lastActivityAt = millis();
  switch (type) {
  case WStype_CONNECTED:
    snprintf(st.serverProto, sizeof(st.serverProto), "%s", ws.serverProtocol().c_str());
    if (ws.serverProtocol() != panel::SUBPROTOCOL) { // §1: no echo -> close, retry
      Serial.println("Remote: backend did not echo panel.v1, closing");
      st.protoMismatch++;
      requestClose(
          "no panel.v1 echo"); // closed by the task loop, not from inside the library callback
      break;
    }
    st.connects++;
    st.connectedAt = millis();
    {
      Lock l;
      outCount = 0;
      outBinPending = false;
      inCount = 0;
      evConnected = true;
    }
    linkUp = true;
    break;
  case WStype_DISCONNECTED: {
    ws.clearServerProtocol();
    Lock l;
    st.disconnects++;
    st.lastDisconnectAt = millis();
    st.connectedAt = 0;
    snprintf(st.lastDisconnect, sizeof(st.lastDisconnect), "%.*s",
             payload ? (int)(len < 39 ? len : 39) : 0, payload ? (const char *)payload : "");
    if (payload && len && strstr((const char *)payload, "HTTP 401")) evAuth401 = true;
    evDisconnected = true;
    linkUp = false;
    break;
  }
  case WStype_BIN:
  case WStype_TEXT: {
    const bool bin = type == WStype_BIN;
    Lock l;
    if (bin)
      st.binRx++;
    else
      st.textRx++;
    InMsg *slot = nullptr;
    if (bin && inCount && inQ[(inHead + inCount - 1) % IN_TEXT_SLOTS].binary) {
      slot = &inQ[(inHead + inCount - 1) % IN_TEXT_SLOTS]; // newest frame wins
      inFrameDrops++;
      st.inDrops++;
    } else if (inCount < IN_TEXT_SLOTS && (bin || len < IN_TEXT_MAX)) {
      slot = &inQ[(inHead + inCount) % IN_TEXT_SLOTS];
      inCount++;
    } else {
      st.inDrops++;
      if (bin) inFrameDrops++; // queue full (main loop stalled); JSON too big/full is dropped
      break;
    }
    slot->binary = bin;
    // Oversize binaries are cut to IN_SLOT_MAX: they still fail the length check.
    slot->len = len > IN_SLOT_MAX ? IN_SLOT_MAX : len;
    memcpy(slot->data, payload, slot->len);
    slot->data[slot->len] = 0;
    break;
  }
  case WStype_ERROR:
    st.wsErrors++;
    break;
  default: // PING / PONG / fragments: activity only
    break;
  }
}

void startClient() {
  if (wsBegun) {
    snprintf(st.lastCloseCause, sizeof(st.lastCloseCause), "reconfigure");
    st.lastCloseAt = millis();
    ws.disconnect();
    wsBegun = false;
  }
  linkUp = false;
  if (!taskEnabled) return;
  panel::WsUrl u;
  if (!panel::parseWsUrl(taskUrl, u)) return;
  // Protocol "" so the library adds no Sec-WebSocket-Protocol of its own; we
  // send it (and the bearer token) as extra headers. Never in the URL.
  if (u.secure) {
    // M1: TLS without certificate verification (library calls setInsecure()).
    // M3: pass a CA (ISRG Root X1) via beginSslWithCA / setCACertBundle.
    ws.beginSSL(u.host, u.port, u.path, "", "");
  } else {
    ws.begin(u.host, u.port, u.path, "");
  }
  ws.setExtraHeaders(cfgHeaders);
  ws.onEvent(onEvent);
  ws.setReconnectInterval(panel::BACKOFF_MIN_MS);
  ws.enableHeartbeat(15000, 5000, 2); // our pings too; a dead TCP shows up fast
  ws.clearServerProtocol();
  wsBegun = true;
  Serial.print("Remote: connecting to ");
  Serial.println(taskUrl);
}

void linkTask(void *) {
  unsigned long seenFail = 0;
  for (;;) {
    if (reqReconfig) {
      reqReconfig = false;
      startClient();
      seenFail = ws.lastFailAt();
    }
    if (wsBegun && WiFi.status() == WL_CONNECTED) {
      if (reqClose) {
        reqClose = false;
        snprintf(st.lastCloseCause, sizeof(st.lastCloseCause), "%s",
                 closeWhy ? (const char *)closeWhy : "close requested");
        st.lastCloseAt = millis();
        Serial.print("Remote: closing link: ");
        Serial.println(st.lastCloseCause);
        ws.disconnect();
      }
      if (reqInterval) {
        ws.setReconnectInterval(reqInterval);
        reqInterval = 0;
      }
      tcpBusy = true;
      ws.loop(); // may block this task while connecting, never the main loop
      tcpBusy = false;
      if (ws.lastFailAt() != seenFail && ws.lastFailAt() != 0) { // attempt failed / dropped
        seenFail = ws.lastFailAt();
        ws.clearServerProtocol();
        ws.setReconnectInterval(panel::BACKOFF_MAX_MS); // placeholder until main sends the backoff
        Lock l;
        evFailures++;
        st.connectFails++;
      }
      if (linkUp) {
        for (;;) {
          static char msg[OUT_TEXT_MAX];
          size_t n;
          {
            Lock l;
            if (!outCount) break;
            n = outTextLen[outHead];
            memcpy(msg, outText[outHead], n);
            outHead = (outHead + 1) % OUT_TEXT_SLOTS;
            outCount--;
          }
          ws.sendTXT((uint8_t *)msg, n);
        }
        static uint8_t bin[FRAME_BYTES];
        bool haveBin = false;
        {
          Lock l;
          if (outBinPending) {
            memcpy(bin, outBin, sizeof(bin));
            outBinPending = false;
            haveBin = true;
          }
        }
        if (haveBin) ws.sendBIN(bin, sizeof(bin));
      }
    } else if (wsBegun && linkUp) {
      snprintf(st.lastCloseCause, sizeof(st.lastCloseCause), "wifi lost");
      st.lastCloseAt = millis();
      ws.disconnect(); // Wi-Fi gone
    }
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

// ---- session IO (main loop) ---------------------------------------------------

void ioSendText(const char *s, size_t n) {
  Lock l;
  if (n >= OUT_TEXT_MAX || outCount == OUT_TEXT_SLOTS) { // too big, or backend not reading: drop
    st.outDrops++;
    return;
  }
  const uint8_t slot = (outHead + outCount) % OUT_TEXT_SLOTS;
  memcpy(outText[slot], s, n);
  outTextLen[slot] = n;
  outCount++;
}
void ioSendBinary(const uint8_t *b, size_t n) {
  if (n != FRAME_BYTES) return;
  Lock l;
  memcpy(outBin, b, n);
  outBinPending = true;
}
void ioClose(const char *why) {
  requestClose(why);
}
void ioPersistKilled(bool k) {
  saveKilled(k);
}
void ioSetClock(uint32_t epoch) {
  if (!clockmode::timeValid()) timeSetEpoch(epoch);
}
int ioRssi() {
  return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
}
uint32_t ioHeap() {
  return ESP.getFreeHeap();
}

const char *bootReason() {
  switch (esp_reset_reason()) {
  case ESP_RST_POWERON:
    return "poweron";
  case ESP_RST_SW:
    return "sw";
  case ESP_RST_PANIC:
    return "panic";
  case ESP_RST_INT_WDT:
  case ESP_RST_TASK_WDT:
  case ESP_RST_WDT:
    return "wdt";
  case ESP_RST_BROWNOUT:
    return "brownout";
  case ESP_RST_DEEPSLEEP:
    return "deepsleep";
  case ESP_RST_EXT:
    return "external";
  default:
    return "other";
  }
}

String macId() {
  const uint64_t mac = ESP.getEfuseMac();
  char b[20];
  snprintf(b, sizeof(b), "rpp-%02x%02x%02x%02x%02x%02x", (uint8_t)mac, (uint8_t)(mac >> 8),
           (uint8_t)(mac >> 16), (uint8_t)(mac >> 24), (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
  return String(b);
}

} // namespace

namespace panellink {

const char *effectiveUrl() {
  return remoteUrl[0] ? remoteUrl : cfgBackendUrl;
}

bool configured() {
  return remoteEnabled && effectiveUrl()[0] && cfgToken[0] && urlValid(effectiveUrl());
}

bool urlValid(const char *url) {
  if (url[0] == '\0') return true;
  if (strlen(url) > REMOTE_URL_MAX) return false;
  panel::WsUrl u;
  return panel::parseWsUrl(url, u);
}

String deviceId() {
  return String(cfgId);
}

Stats stats() {
  if (!mtx) return st; // link never started (hotspot mode)
  Lock l;
  return st;
}

void configure(const char *backendUrl, const char *token, const char *id) {
  cfgBackendUrl = backendUrl ? backendUrl : "";
  snprintf(cfgToken, sizeof(cfgToken), "%s", token ? token : "");
  if (id && id[0])
    snprintf(cfgId, sizeof(cfgId), "%s", id);
  else
    snprintf(cfgId, sizeof(cfgId), "%s", macId().c_str());
  snprintf(cfgHeaders, sizeof(cfgHeaders), "Authorization: Bearer %s\r\nSec-WebSocket-Protocol: %s",
           cfgToken, panel::SUBPROTOCOL);
  static session::IO io{ioSendText, ioSendBinary, ioClose, ioPersistKilled,
                        ioSetClock, ioRssi,       ioHeap};
  static session::DeviceInfo dev{cfgId, FW_VERSION, bootReason()};
  session::begin(io, dev, remoteKilledAtBoot, configured(), millis());
}

void start() {
  if (task) return;
  mtx = xSemaphoreCreateMutex();
  started = true;
  reconfigure();
  // Core 0 next to the Wi-Fi stack; Arduino's loop() runs on core 1.
  xTaskCreatePinnedToCore(linkTask, "panel-link", 12288, nullptr, 1, &task, 0);
}

void reconfigure() {
  session::setLinkEnabled(configured(), millis());
  if (!started) return;
  snprintf(taskUrl, sizeof(taskUrl), "%s", effectiveUrl());
  taskEnabled = configured();
  reqReconfig = true;
}

const char *status() {
  if (!effectiveUrl()[0] || !cfgToken[0]) return "disabled";
  if (!remoteEnabled) return "off";
  if (apMode) return "ap-mode";
  if (!started || WiFi.status() != WL_CONNECTED) return "no-wifi";
  if (!session::connected()) return "connecting";
  return session::helloAcked() ? "live" : "handshake";
}

void loop(uint32_t now) {
  if (!started) {
    session::tick(now); // fail-safe timer still runs (e.g. hotspot mode)
    return;
  }
  bool conn = false, disc = false, auth = false;
  uint32_t fails = 0, drops = 0;
  {
    Lock l;
    conn = evConnected, disc = evDisconnected, auth = evAuth401, fails = evFailures;
    evConnected = evDisconnected = evAuth401 = false;
    evFailures = 0;
    drops = inFrameDrops;
    inFrameDrops = 0;
  }
  if (disc) session::onDisconnected(now);
  if (auth) session::onAuthRejected();
  for (uint32_t i = 0; i < fails; i++)
    reqInterval = session::nextReconnectDelayMs(random(1000) / 1000.0);
  if (conn) session::onConnected(now);
  if (drops) session::addDrops(drops);
  // lastActivityAt is stamped on the link task and can be a few ms newer than
  // this loop's `now`: never let it run ahead (unsigned wrap made the silence
  // watchdog fire on every message, closing the link right after hello_ack).
  uint32_t act = lastActivityAt;
  if (act && (int32_t)(act - now) > 0) act = now;
  if (act) session::onActivity(act);
  // Up to 4 queued messages per loop, in arrival order.
  static InMsg m;
  for (uint8_t k = 0; k < IN_TEXT_SLOTS; k++) {
    {
      Lock l;
      if (!inCount) break;
      m.binary = inQ[inHead].binary;
      m.len = inQ[inHead].len;
      memcpy(m.data, inQ[inHead].data, m.len + 1);
      inHead = (inHead + 1) % IN_TEXT_SLOTS;
      inCount--;
    }
    if (m.binary)
      session::onBinary(m.data, m.len, now);
    else
      session::onText((const char *)m.data, m.len, now);
  }
  session::tick(now);
}

} // namespace panellink
