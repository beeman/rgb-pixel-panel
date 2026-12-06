// panel.v1 session state machine (backend/PROTOCOL.md §2-§5), transport-agnostic.
//
// link.cpp feeds it socket events and messages on the MAIN loop and gives it
// send/close callbacks; tests/sim drives it directly with the same message
// sequences a backend sends (backend/server.ts). Nothing here touches Wi-Fi or sockets.
//
// Covers: hello / hello_ack, seq + stale handling, binary FRAME (grid check,
// newest wins, durationMs), mode / blank / resume / config, ack (immediate for
// JSON, coalesced <= 1 per 250 ms for frames), nack codes, hb every hbSec,
// FRAME_REPORT at <= reportFps, kill persistence, 20 s fail-safe to idle,
// 45 s silence watchdog, reconnect backoff, and the local "managed" policy.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace session {

struct IO {
  void (*sendText)(const char *s, size_t n);
  void (*sendBinary)(const uint8_t *b, size_t n);
  void (*closeLink)(
      const char *why); // drop the socket (why is recorded); the link reconnects with backoff
  void (*persistKilled)(bool killed); // immediate NVS write (not debounced)
  void (*setClock)(uint32_t epochS);  // optional: clock from hello_ack.serverTimeMs
  int (*rssi)();
  uint32_t (*freeHeap)();
};

struct DeviceInfo {
  const char *deviceId;
  const char *fw;
  const char *bootReason; // "poweron", "sw", "panic", ...
};

constexpr uint32_t FAILSAFE_MS = 20000;      // backend unreachable -> idle mode
constexpr uint32_t SILENCE_MS = 45000;       // no server traffic -> reconnect
constexpr uint32_t FRAME_ACK_EVERY_MS = 250; // coalesced frame acks

void begin(const IO &i, const DeviceInfo &d, bool killedAtBoot, bool linkOn, uint32_t now);
void setLinkEnabled(bool on, uint32_t now);

// Transport events (main loop).
void onConnected(uint32_t now); // socket up, sub-protocol panel.v1 confirmed -> sends hello
void onDisconnected(uint32_t now);
// Any server traffic, pings included. `at` may come from another thread's
// clock read, so it can be slightly AHEAD of the caller's `now`; all time
// comparisons in session.cpp are wrap-safe signed differences.
void onActivity(uint32_t at);
void onText(const char *s, size_t n, uint32_t now);
void onBinary(const uint8_t *b, size_t n, uint32_t now);
void onAuthRejected();     // HTTP 401 on upgrade: next retry after 60 s
void addDrops(uint32_t n); // frames the transport overwrote before we saw them
void tick(uint32_t now);   // timers: acks, hb, reports, durations, fail-safe, silence

uint32_t nextReconnectDelayMs(double rnd01); // backoff incl. jitter / 60 s auth wait

// State for /api/state, the page and the managed policy.
bool linkEnabled();
bool connected();
bool helloAcked();
bool killed();
bool managed();                     // connected + hello_ack + policy on + not released
void releaseManaged(bool released); // /api/set?managed=0|1 (until reboot/reconnect)
bool released();
uint32_t lastSeq();
uint32_t drops();
uint8_t reportFps();
uint8_t hbSec();
const char *idleKey();
const char *lastError();
uint32_t framesApplied();

// Diagnostics (session part of /api/state.remote.diag; link.h has the transport part).
struct Diag {
  uint32_t helloSent, helloAcks, commands, nacksSent, jsonErrors, silenceCloses, versionRejects;
  uint32_t lastErrorAt; // millis of lastError(), 0 = never
  uint32_t lastRxAt;    // millis of last server traffic
  uint32_t ackedAt;     // millis of the last hello_ack, 0 = never
};
Diag diag();
} // namespace session
