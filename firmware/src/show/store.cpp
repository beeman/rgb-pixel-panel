// NVS storage for show scripts (namespace "show"): one string per script
// ("social", "full") plus the last-used script id. Board only; the sim
// provides an in-memory fake with the same functions.
#include <Preferences.h>
#include "script.h"

namespace show {

static Preferences p;

bool storeLoad(uint8_t id, char *buf, size_t cap) {
  if (id >= SCRIPT_COUNT || !p.begin("show", true)) return false;
  const char *k = scriptName(id);
  bool ok = false;
  if (p.isKey(k)) {
    const size_t n = p.getString(k, buf, cap);
    ok = n > 0 && n < cap;
  }
  p.end();
  return ok;
}

bool storeSave(uint8_t id, const char *json) {
  if (id >= SCRIPT_COUNT || !p.begin("show", false)) return false;
  const size_t n = p.putString(scriptName(id), json);
  p.end();
  return n == strlen(json);
}

void storeErase(uint8_t id) {
  if (id >= SCRIPT_COUNT || !p.begin("show", false)) return;
  p.remove(scriptName(id));
  p.end();
}

uint8_t storeLoadLast() {
  uint8_t v = 0;
  if (p.begin("show", true)) {
    v = p.getUChar("last", 0);
    p.end();
  }
  return v;
}

void storeSaveLast(uint8_t id) {
  if (!p.begin("show", false)) return;
  if (p.getUChar("last", 255) != id) p.putUChar("last", id); // no needless flash wear
  p.end();
}

} // namespace show
