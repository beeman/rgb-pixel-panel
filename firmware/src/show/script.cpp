#include "script.h"
#include <math.h>
#include <ArduinoJson.h>
#include "../modes/registry.h"

namespace show {

static const char *const NAMES[SCRIPT_COUNT] = {"social", "full"};

const char *scriptName(uint8_t id) {
  return id < SCRIPT_COUNT ? NAMES[id] : "?";
}

int scriptId(const char *name) {
  for (uint8_t i = 0; i < SCRIPT_COUNT; i++)
    if (name && strcmp(name, NAMES[i]) == 0) return i;
  return -1;
}

static void fail(char *err, size_t cap, const char *fmt, int step, const char *what) {
  if (!err || !cap) return;
  if (step >= 0)
    snprintf(err, cap, "step %d: ", step + 1);
  else
    err[0] = '\0';
  const size_t n = strlen(err);
  snprintf(err + n, cap - n, fmt, what ? what : "");
}

static bool modeAllowed(const char *key) {
  static const char *const NO[] = {"demo", "show", "remote", "calibrate", "clock", "daynight"};
  for (const char *n : NO)
    if (strcmp(key, n) == 0) return false;
  return true;
}

static bool isHex6(const char *s) {
  if (*s == '#') s++;
  if (strlen(s) != 6) return false;
  for (uint8_t i = 0; i < 6; i++)
    if (!isxdigit((unsigned char)s[i])) return false;
  return true;
}

static int addPool(Script &o, const char *s, size_t n) {
  if (o.poolUsed + n + 1 > POOL_BYTES) return -1;
  const int off = o.poolUsed;
  memcpy(o.pool + off, s, n);
  o.pool[off + n] = '\0';
  o.poolUsed += (uint16_t)(n + 1);
  return off;
}

// Which modes may carry which "until" (a game ends in a way that fits its name).
static bool untilFits(uint8_t until, const char *key, const Mode *m) {
  if (!m->isFinished) return false;
  switch (until) {
  case UNTIL_CLEARED:
    return strcmp(key, "breakout") == 0;
  case UNTIL_GAMEOVER:
    return !strcmp(key, "tetris") || !strcmp(key, "pong") || !strcmp(key, "flappy") ||
           !strcmp(key, "pacman") || !strcmp(key, "invaders");
  case UNTIL_DEAD:
    return strcmp(key, "snake") == 0;
  default:
    return true;
  }
}

bool parse(const char *json, size_t len, Script &o, char *err, size_t errCap) {
  if (err && errCap) err[0] = '\0';
  if (!json || len == 0 || len > MAX_JSON) {
    fail(err, errCap, "script must be 1-%s bytes of JSON", -1, "3000");
    return false;
  }
  JsonDocument d;
  const DeserializationError e = deserializeJson(d, json, len);
  if (e) {
    fail(err, errCap, "bad JSON (%s)", -1, e.c_str());
    return false;
  }
  if (!d.is<JsonObject>() || !d["steps"].is<JsonArray>()) {
    fail(err, errCap, "%s", -1, "need an object with a \"steps\" array");
    return false;
  }
  memset(&o, 0, sizeof(o));
  if (!d["seed"].isNull()) {
    if (!d["seed"].is<uint32_t>()) {
      fail(err, errCap, "%s", -1, "seed must be a whole number");
      return false;
    }
    o.seed = d["seed"].as<uint32_t>();
  }
  JsonArray arr = d["steps"].as<JsonArray>();
  if (arr.size() < 1 || arr.size() > MAX_STEPS) {
    fail(err, errCap, "1-%s steps please", -1, "40");
    return false;
  }
  uint8_t i = 0;
  for (JsonObject st : arr) {
    Step &s = o.steps[i];
    s.text = -1;
    s.label = -1;
    s.turboX10 = 10;
    s.hold = 800;
    if (!st["m"].is<const char *>()) {
      fail(err, errCap, "%s", i, "\"m\" (mode key) is missing");
      return false;
    }
    const char *key = st["m"].as<const char *>();
    const int mi = modeIndex(key);
    if (mi < 0 || !modeAllowed(key)) {
      fail(err, errCap, "mode '%s' unknown or not allowed in a show", i, key);
      return false;
    }
    s.mode = (uint8_t)mi;
    const bool isOff = strcmp(key, "off") == 0;
    const bool isText = strcmp(key, "text") == 0;
    if (!st["ms"].is<uint32_t>()) {
      fail(err, errCap, "%s", i, "\"ms\" (length) must be a whole number");
      return false;
    }
    const uint32_t ms = st["ms"].as<uint32_t>();
    if (ms < (isOff ? 100u : 300u) || ms > 65000u) {
      fail(err, errCap, "ms must be %s", i, isOff ? "100..65000" : "300..65000");
      return false;
    }
    s.ms = (uint16_t)ms;
    if (!st["est"].isNull()) {
      if (!st["est"].is<uint32_t>() || st["est"].as<uint32_t>() > 65000u) {
        fail(err, errCap, "%s", i, "est must be 0..65000");
        return false;
      }
      s.est = (uint16_t)st["est"].as<uint32_t>();
    }
    if (!st["text"].isNull()) {
      if (!isText || !st["text"].is<const char *>()) {
        fail(err, errCap, "%s", i, "text is only for text steps, and must be a string");
        return false;
      }
      const char *t = st["text"].as<const char *>();
      const size_t n = strlen(t);
      if (n == 0 || n > MAX_TEXT) {
        fail(err, errCap, "text must be 1-%s characters", i, "64");
        return false;
      }
      for (size_t k = 0; k < n; k++)
        if ((uint8_t)t[k] < 32 || (uint8_t)t[k] > 126) {
          fail(err, errCap, "%s", i, "text must be printable ASCII");
          return false;
        }
      s.text = (int16_t)addPool(o, t, n);
    } else if (isText) {
      s.text = (int16_t)addPool(o, "Hello friends!", 14);
    }
    if (!st["label"].isNull()) {
      const char *l = st["label"].is<const char *>() ? st["label"].as<const char *>() : nullptr;
      if (!l || strlen(l) > 24) {
        fail(err, errCap, "%s", i, "label must be a string of at most 24 characters");
        return false;
      }
      s.label = (int16_t)addPool(o, l, strlen(l));
    }
    if ((!st["text"].isNull() && s.text < 0) || (!st["label"].isNull() && s.label < 0) ||
        (isText && s.text < 0)) {
      fail(err, errCap, "%s", i, "too much text in this script (420 bytes for texts and labels)");
      return false;
    }
    if (!st["speed"].isNull()) {
      const uint32_t v = st["speed"].is<uint32_t>() ? st["speed"].as<uint32_t>() : 0;
      if (!isText || v < 10 || v > 500) {
        fail(err, errCap, "%s", i, "speed (text steps only) must be 10..500 ms per pixel");
        return false;
      }
      s.speedMs = (uint16_t)v;
    }
    if (!st["colors"].isNull()) {
      if (!st["colors"].is<JsonArray>() || st["colors"].as<JsonArray>().size() > MAX_COLORS_STEP) {
        fail(err, errCap, "%s", i, "colors must be an array of at most 4 \"rrggbb\"");
        return false;
      }
      JsonArray ca = st["colors"].as<JsonArray>();
      for (JsonVariant c : ca) {
        const char *h = c.is<const char *>() ? c.as<const char *>() : "";
        if (!isHex6(h)) {
          fail(err, errCap, "%s", i, "colors must be \"rrggbb\" strings");
          return false;
        }
        s.colors[s.nColors++] = strtoul(*h == '#' ? h + 1 : h, nullptr, 16);
      }
    }
    if (!st["until"].isNull()) {
      const char *u = st["until"].is<const char *>() ? st["until"].as<const char *>() : "";
      s.until = !strcmp(u, "cleared")                              ? UNTIL_CLEARED
                : !strcmp(u, "gameover")                           ? UNTIL_GAMEOVER
                : (!strcmp(u, "snake-dead") || !strcmp(u, "dead")) ? UNTIL_DEAD
                : !strcmp(u, "finished")                           ? UNTIL_FINISHED
                                                                   : UNTIL_NONE;
      if (s.until == UNTIL_NONE) {
        fail(err, errCap, "until must be cleared, gameover, snake-dead or finished (got '%s')", i,
             u);
        return false;
      }
      if (!untilFits(s.until, key, modeAt(mi))) {
        fail(err, errCap, "until '%s' does not fit this mode", i, u);
        return false;
      }
    }
    if (!st["hold"].isNull()) {
      if (!st["hold"].is<uint32_t>() || st["hold"].as<uint32_t>() > 1500u) {
        fail(err, errCap, "%s", i, "hold must be 0..1500 ms");
        return false;
      }
      s.hold = (uint16_t)st["hold"].as<uint32_t>();
    }
    if (!st["turbo"].isNull()) {
      const float t = st["turbo"].is<float>() ? st["turbo"].as<float>() : 0;
      if (t < 1.0f || t > 8.0f) {
        fail(err, errCap, "%s", i, "turbo must be 1..8");
        return false;
      }
      s.turboX10 = (uint8_t)lroundf(t * 10.0f);
    }
    if (!st["preset"].isNull()) {
      const bool game = !strcmp(key, "snake") || !strcmp(key, "breakout") || !strcmp(key, "tetris");
      const uint32_t p = st["preset"].is<uint32_t>() ? st["preset"].as<uint32_t>() : 0;
      if (!game || p < 1 || p > 40) {
        fail(err, errCap, "%s", i, "preset is for snake/breakout/tetris, 1..40");
        return false;
      }
      s.preset = (uint8_t)p;
    }
    if (!st["seed"].isNull()) {
      if (!st["seed"].is<uint32_t>()) {
        fail(err, errCap, "%s", i, "seed must be a whole number");
        return false;
      }
      s.seed = st["seed"].as<uint32_t>();
    }
    i++;
  }
  o.n = i;
  return true;
}

const char *stepLabel(const Script &s, uint8_t i) {
  if (i >= s.n) return "";
  if (s.steps[i].label >= 0) return s.pool + s.steps[i].label;
  return modeAt(s.steps[i].mode)->label;
}

const char *stepText(const Script &s, uint8_t i) {
  return (i < s.n && s.steps[i].text >= 0) ? s.pool + s.steps[i].text : nullptr;
}

} // namespace show
