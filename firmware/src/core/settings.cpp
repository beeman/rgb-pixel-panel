#include "settings.h"
#include <Preferences.h>
#include "../modes/colors/text.h"
#include "../modes/registry.h"
#include "display.h"
#include "state.h"

static Preferences prefs;
bool remoteKilledAtBoot = false;

static void savePrefs() {
  if (!prefs.begin("matrix", false)) {
    Serial.println("NVS write failed to open");
    return;
  }
  // Never boot into "remote" (no stream yet) or "show" (started on purpose):
  // save the mode it falls back to.
  const Mode *m = currentModePtr();
  if (m == &mode_remote || m == &mode_show) {
    const int prev = previousModeIndex();
    m = (prev >= 0 && modeAt(prev) != &mode_remote && modeAt(prev) != &mode_show)
            ? modeAt(prev)
            : modeAt(modeIndex(DEFAULT_MODE_KEY));
  }
  prefs.putString("mode", m->key);
  prefs.putUChar("bright", brightness);
  prefs.putUChar("ncol", paletteCount);
  prefs.putBytes("pal", palette, sizeof(palette));
  prefs.putString("text", scrollText);
  prefs.putBool("serp", layoutSerpentine);
  prefs.putUShort("rot", layoutRotate);
  prefs.putBool("flipx", layoutFlipX);
  prefs.putBool("colmaj", layoutColMajor);
  prefs.putUShort("demosec", demoSeconds);
  prefs.putString("rurl", remoteUrl);
  prefs.putBool("ren", remoteEnabled);
  prefs.end();
  Serial.println("State saved");
}

void loadPrefs() {
  if (!prefs.begin("matrix", true)) {
    return;
  }
  if (prefs.isKey("mode")) {
    const String key = prefs.getString("mode", DEFAULT_MODE_KEY);
    const int i = modeIndex(key.c_str());
    if (i >= 0 && modeAt(i) != &mode_remote && modeAt(i) != &mode_show) setCurrentIndexOnly(i);
  }
  if (prefs.isKey("bright")) {
    setBrightnessClamped(prefs.getUChar("bright", DEFAULT_BRIGHTNESS));
  }
  if (prefs.isKey("ncol")) {
    uint8_t n = prefs.getUChar("ncol", 0);
    if (n > MAX_COLORS) n = MAX_COLORS;
    paletteCount = n;
    prefs.getBytes("pal", palette, sizeof(palette));
  }
  if (prefs.isKey("text")) {
    setScrollText(prefs.getString("text", "Hello"));
  }
  if (prefs.isKey("serp")) layoutSerpentine = prefs.getBool("serp", DEFAULT_SERPENTINE);
  if (prefs.isKey("rot")) {
    const uint16_t r = prefs.getUShort("rot", DEFAULT_ROTATE);
    if (r == 0 || r == 90 || r == 180 || r == 270) layoutRotate = r;
  }
  if (prefs.isKey("flipx")) layoutFlipX = prefs.getBool("flipx", DEFAULT_FLIPX);
  if (prefs.isKey("colmaj")) layoutColMajor = prefs.getBool("colmaj", DEFAULT_COLMAJOR);
  if (prefs.isKey("demosec")) {
    const uint16_t s = prefs.getUShort("demosec", DEMO_DEFAULT_SECONDS);
    if (s >= DEMO_MIN_SECONDS && s <= DEMO_MAX_SECONDS) demoSeconds = s;
  }
  if (prefs.isKey("rurl")) {
    const String u = prefs.getString("rurl", "");
    if (u.length() <= REMOTE_URL_MAX) strlcpy(remoteUrl, u.c_str(), sizeof(remoteUrl));
  }
  if (prefs.isKey("ren")) remoteEnabled = prefs.getBool("ren", true);
  if (prefs.isKey("killed")) remoteKilledAtBoot = prefs.getBool("killed", false);
  prefs.end();
}

// Kill state (panel.v1 "blank"): written at once, never debounced.
void saveKilled(bool killed) {
  if (!prefs.begin("matrix", false)) {
    Serial.println("NVS write failed to open");
    return;
  }
  prefs.putBool("killed", killed);
  prefs.end();
}

void maybeSave(uint32_t now) {
  if (!saveSuspended && prefsDirty && (now - lastChangeAt >= SAVE_DEBOUNCE_MS)) {
    savePrefs();
    prefsDirty = false;
  }
}
