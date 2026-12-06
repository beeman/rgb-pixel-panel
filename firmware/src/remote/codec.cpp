#include "codec.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace panel {

const char *nackName(NackCode c) {
  switch (c) {
  case NACK_BAD_GRID:
    return "bad_grid";
  case NACK_BAD_FRAME:
    return "bad_frame";
  case NACK_BAD_MODE:
    return "bad_mode";
  case NACK_BAD_PARAMS:
    return "bad_params";
  case NACK_KILLED:
    return "killed";
  case NACK_STALE_SEQ:
    return "stale_seq";
  case NACK_BAD_VERSION:
    return "bad_version";
  default:
    return "";
  }
}

static uint32_t rd32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

NackCode decodeFrame(const uint8_t *buf, size_t len, FrameHeader &h, bool &seqReadable,
                     const char **msg) {
  memset(&h, 0, sizeof(h));
  seqReadable = len >= 7;
  if (len >= 1) h.type = buf[0];
  if (len >= 2) h.version = buf[1];
  if (len >= 3) h.flags = buf[2];
  if (seqReadable) h.seq = rd32(buf + 3);
  const char *m = nullptr;
  NackCode code = NACK_NONE;
  if (len < FRAME_HEADER_BYTES) {
    code = NACK_BAD_FRAME, m = "short header";
  } else {
    h.w = buf[7];
    h.h = buf[8];
    h.fmt = buf[9];
    h.durationMs = (uint16_t)(buf[10] | (buf[11] << 8));
    if (h.type != BIN_FRAME && h.type != BIN_FRAME_REPORT)
      code = NACK_BAD_FRAME, m = "bad type";
    else if (h.version != PROTOCOL_VERSION)
      code = NACK_BAD_VERSION, m = "bad version";
    else if (h.fmt != FMT_RGB888)
      code = NACK_BAD_FRAME, m = "bad fmt";
    else if (h.w == 0 || h.h == 0)
      code = NACK_BAD_FRAME, m = "zero grid";
    else if (len != FRAME_HEADER_BYTES + (size_t)h.w * h.h * 3)
      code = NACK_BAD_FRAME, m = "bad length";
  }
  if (msg) *msg = m;
  return code;
}

void encodeFrameHeader(const FrameHeader &h, uint8_t o[FRAME_HEADER_BYTES]) {
  o[0] = h.type;
  o[1] = h.version;
  o[2] = h.flags;
  o[3] = (uint8_t)h.seq;
  o[4] = (uint8_t)(h.seq >> 8);
  o[5] = (uint8_t)(h.seq >> 16);
  o[6] = (uint8_t)(h.seq >> 24);
  o[7] = h.w;
  o[8] = h.h;
  o[9] = h.fmt;
  o[10] = (uint8_t)h.durationMs;
  o[11] = (uint8_t)(h.durationMs >> 8);
}

bool isHex6(const char *s) {
  if (!s) return false;
  for (int i = 0; i < 6; i++)
    if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return false;
  return s[6] == '\0';
}

bool isPrintableAscii(const char *s, size_t len) {
  for (size_t i = 0; i < len; i++)
    if ((uint8_t)s[i] < 0x20 || (uint8_t)s[i] > 0x7e) return false;
  return true;
}

const char *validateModeParams(const ModeParams &p, uint8_t maxTextLen, int cap) {
  if (p.hasText) {
    if (!p.textIsString || p.textLen > maxTextLen) return "text too long";
    if (!isPrintableAscii(p.text, p.textLen)) return "text not printable ascii";
  }
  if (p.hasColors) {
    if (!p.colorsIsArray || p.colorCount > MAX_PARAM_COLORS) return "too many colors";
    for (uint8_t i = 0; i < p.colorCount; i++)
      if (!isHex6(p.colors[i])) return "bad color";
  }
  if (p.hasBrightness) {
    const double b = p.brightness;
    if (!p.brightnessIsNumber || b != floor(b) || b < 0 || b > cap) return "brightness over cap";
  }
  return nullptr;
}

const char *const REMOTE_MODES[] = {"solid",   "sparkle", "rain",  "text", "fire", "solana",
                                    "rainbow", "plasma",  "heart", "off",  "demo", "remote"};
const uint8_t REMOTE_MODE_COUNT = sizeof(REMOTE_MODES) / sizeof(REMOTE_MODES[0]);

bool isRemoteMode(const char *key) {
  if (!key) return false;
  for (uint8_t i = 0; i < REMOTE_MODE_COUNT; i++)
    if (strcmp(key, REMOTE_MODES[i]) == 0) return true;
  return false;
}

bool parseWsUrl(const char *url, WsUrl &out) {
  if (!url) return false;
  for (const char *c = url; *c; c++)
    if (*c <= ' ' || *c > '~') return false;
  const char *p;
  if (strncmp(url, "ws://", 5) == 0) {
    out.secure = false, out.port = 80, p = url + 5;
  } else if (strncmp(url, "wss://", 6) == 0) {
    out.secure = true, out.port = 443, p = url + 6;
  } else {
    return false;
  }
  const char *e = p;
  while (*e && *e != ':' && *e != '/') e++;
  const size_t hl = e - p;
  if (hl == 0 || hl >= sizeof(out.host)) return false;
  memcpy(out.host, p, hl);
  out.host[hl] = '\0';
  p = e;
  if (*p == ':') {
    p++;
    if (*p < '0' || *p > '9') return false;
    char *end;
    const long port = strtol(p, &end, 10);
    if (port < 1 || port > 65535) return false;
    out.port = (uint16_t)port;
    p = end;
  }
  if (*p == '\0') {
    strcpy(out.path, "/");
    return true;
  }
  if (*p != '/' || strlen(p) >= sizeof(out.path)) return false;
  strcpy(out.path, p);
  return true;
}

uint32_t Backoff::next(double rnd01) {
  const double jitter = 0.8 + 0.4 * rnd01; // +-20 %
  const uint32_t d = (uint32_t)(baseMs * jitter);
  baseMs = baseMs * 2 > BACKOFF_MAX_MS ? BACKOFF_MAX_MS : baseMs * 2;
  return d;
}

void Backoff::disconnected(uint32_t now) {
  if (up && now - upSince >= BACKOFF_STABLE_MS) baseMs = BACKOFF_MIN_MS;
  up = false;
}

} // namespace panel
