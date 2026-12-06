// panel.v1 wire codec (backend/PROTOCOL.md §3-§5): binary frame header, mode-param
// validation, the remote mode allowlist and backend URL parsing.
// Pure C++: no Arduino, Wi-Fi or heap. tests/sim compiles it and checks it
// against the golden bytes and validateModeParams() cases of backend/protocol.ts.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace panel {

constexpr uint8_t PROTOCOL_VERSION = 1;
constexpr const char *SUBPROTOCOL = "panel.v1";
constexpr size_t FRAME_HEADER_BYTES = 12;
constexpr uint8_t BIN_FRAME = 0x01;        // backend -> device
constexpr uint8_t BIN_FRAME_REPORT = 0x02; // device -> backend
constexpr uint8_t FLAG_LOCAL = 0x01;
constexpr uint8_t FMT_RGB888 = 0;
constexpr uint8_t MAX_TEXT_LEN = 32;  // hello.limits.maxTextLen
constexpr uint8_t MAX_FRAME_FPS = 15; // hello.limits.maxFrameFps
constexpr uint8_t MAX_PARAM_COLORS = 4;

enum NackCode : uint8_t {
  NACK_NONE,
  NACK_BAD_GRID,
  NACK_BAD_FRAME,
  NACK_BAD_MODE,
  NACK_BAD_PARAMS,
  NACK_KILLED,
  NACK_STALE_SEQ,
  NACK_BAD_VERSION
};
const char *nackName(NackCode c); // "bad_grid", ...

struct FrameHeader {
  uint8_t type;
  uint8_t version;
  uint8_t flags;
  uint32_t seq;
  uint8_t w;
  uint8_t h;
  uint8_t fmt;
  uint16_t durationMs;
};

// Same checks and order as decodeFrame() in backend/protocol.ts. On failure
// returns NACK_BAD_FRAME or NACK_BAD_VERSION and sets *msg; `hdr` holds
// whatever could be read and `seqReadable` says whether hdr.seq is valid.
NackCode decodeFrame(const uint8_t *buf, size_t len, FrameHeader &hdr, bool &seqReadable,
                     const char **msg);
void encodeFrameHeader(const FrameHeader &hdr, uint8_t out[FRAME_HEADER_BYTES]);

// Mode params as received (pointers into the parsed JSON, not copies).
struct ModeParams {
  bool hasText = false;
  bool textIsString = true;
  const char *text = nullptr;
  size_t textLen = 0;
  bool hasColors = false;
  bool colorsIsArray = true;
  uint8_t colorCount = 0;     // entries seen (may exceed 4; only 8 are kept)
  const char *colors[8] = {}; // nullptr = entry was not a string
  bool hasBrightness = false;
  bool brightnessIsNumber = true;
  double brightness = 0;
};
// nullptr if ok, else the same message validateModeParams() returns.
const char *validateModeParams(const ModeParams &p, uint8_t maxTextLen, int brightnessCap);

bool isHex6(const char *s); // ^[0-9a-f]{6}$
bool isPrintableAscii(const char *s, size_t len);
bool isRemoteMode(const char *key); // REMOTE_MODES allowlist (§5) incl. "remote"
extern const char *const REMOTE_MODES[];
extern const uint8_t REMOTE_MODE_COUNT;

// ws://host[:port][/path] or wss://... (default ports 80/443, path "/").
struct WsUrl {
  bool secure;
  char host[64];
  uint16_t port;
  char path[96];
};
bool parseWsUrl(const char *url, WsUrl &out);

// Reconnect backoff (§1): 1 s, 2 s, 4 s ... 60 s, +-20 % jitter, reset after
// the connection stayed up 30 s. `rnd01` in [0,1) supplies the jitter.
struct Backoff {
  uint32_t baseMs = 1000;
  uint32_t next(double rnd01); // returns the delay, then doubles the base
  void connected(uint32_t now) {
    upSince = now;
    up = true;
  }
  void disconnected(uint32_t now); // resets the base if up >= 30 s
  void reset() { baseMs = 1000; }
  uint32_t upSince = 0;
  bool up = false;
};
constexpr uint32_t BACKOFF_MIN_MS = 1000, BACKOFF_MAX_MS = 60000, BACKOFF_STABLE_MS = 30000;
constexpr uint32_t AUTH_RETRY_MS = 60000; // after 401 / 4400 / 4401

} // namespace panel
