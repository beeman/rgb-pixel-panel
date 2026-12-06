// panel.v1 transport: outbound WebSocket to the backend.
// ESP32-only (Wi-Fi + WebSockets library); the protocol logic lives in
// session.cpp. Excluded from tests/sim like src/net.
#pragma once
#include <Arduino.h>

namespace panellink {
// From secrets.h (BACKEND_URL / DEVICE_TOKEN / DEVICE_ID; "" = default).
// Empty URL (and no NVS override) or empty token = link compiled in but off.
void configure(const char *backendUrl, const char *token, const char *deviceId);
void start();            // once STA Wi-Fi is up (never in hotspot mode)
void reconfigure();      // remoteUrl / remoteEnabled changed (from /api/set)
void loop(uint32_t now); // main loop: pump events into the session, run its timers

const char *effectiveUrl(); // NVS override, else BACKEND_URL
bool configured();          // URL + token present and remoteEnabled
const char *status();       // disabled | off | ap-mode | no-wifi | connecting | handshake | live
String deviceId();
bool urlValid(const char *url);

// Transport diagnostics (/api/state.remote.diag). Written on the link task
// and the main loop; plain counters, read for display only.
struct Stats {
  uint32_t connects;       // WebSocket handshakes completed (101 + sub-protocol ok)
  uint32_t connectFails;   // TCP/handshake attempts that failed
  uint32_t disconnects;    // disconnect events
  uint32_t protoMismatch;  // server did not echo panel.v1
  uint32_t wsErrors;       // library ERROR events
  uint32_t textRx, binRx;  // messages received
  uint32_t inDrops;        // frames replaced/dropped in the inbound queue
  uint32_t outDrops;       // outgoing messages dropped (queue full / too big)
  char lastDisconnect[40]; // library's reason text ("HTTP 401", "Connection lost", ...) or ""
  char lastCloseCause[40]; // who closed from our side: why string, or "" (peer/library)
  char serverProto[16];    // Sec-WebSocket-Protocol the server answered with
  uint32_t lastDisconnectAt, lastCloseAt, connectedAt; // millis, 0 = never
};
Stats stats(); // "" or ws(s)://host[:port][/path], <= REMOTE_URL_MAX
} // namespace panellink
