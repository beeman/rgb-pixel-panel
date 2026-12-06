// 8x8 WS2812B matrix controlled from a web page served by an ESP32-S3.
//
// - Joins your Wi-Fi (secrets.h) or, if that is empty / fails within
//   WIFI_TIMEOUT_MS, starts an access point "RGB-Pixel-Panel-XXXX" (last 4 hex of the MAC) at 192.168.4.1.
// - mDNS name: http://rgb-pixel-panel.local (both modes).
// - Everything else lives in src/ (see README.md for the layout):
//     src/core   config.h (pins, limits), display (xy/layout, limiter), state, settings (NVS)
//     src/net    Wi-Fi + hotspot fallback + mDNS, NTP time
//     src/remote backend link (panel.v1): codec, session, transport
//     src/web    HTTP server, JSON API, the page
//     src/modes  mode interface + registry, one file per mode
//     src/demo   demo mode (cycles through the moving modes)
// - loop() never blocks: WebServer.handleClient() plus millis()-timed frames.

#include <Arduino.h>

#include "secrets.h" // WIFI_SSID / WIFI_PASSWORD [+ BACKEND_URL, DEVICE_TOKEN, DEVICE_ID]
// Backend link (all optional; see secrets.example.h).
#ifndef BACKEND_URL
#define BACKEND_URL "" // empty = link off (unless set later via /api/set?remote_url=)
#endif
#ifndef DEVICE_TOKEN
#ifdef REMOTE_TOKEN
#define DEVICE_TOKEN REMOTE_TOKEN // older name
#else
#define DEVICE_TOKEN                                                                               \
  "dev-token" // matches backend/.env.example; set your own for anything beyond a test LAN
#endif
#endif
#ifndef DEVICE_ID
#define DEVICE_ID "" // empty = "rpp-" + MAC
#endif
#include "src/core/config.h"
#include "src/core/button.h"
#include "src/core/display.h"
#include "src/core/rng.h"
#include "src/core/settings.h"
#include "src/core/state.h"
#include "src/modes/registry.h"
#include "src/net/network.h"
#include "src/net/ntp.h"
#include "src/remote/link.h"
#include "src/remote/session.h"
#include "src/show/show.h"

// BOOT button (GPIO0, active low): short press = start / restart the last-used
// show, hold 1 s = stop it. Ignored while the board boots (strapping pin).
constexpr uint8_t BOOT_BUTTON_PIN = 0;
static Button bootButton;

void setup() {
  Serial.begin(115200);
  const uint32_t waitStart = millis();
  while (!Serial && (millis() - waitStart) < 2000) {
  }

  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);
  bootButton.begin(millis());

  pixels.begin();
  setBrightnessClamped(DEFAULT_BRIGHTNESS);
  pixels.clear();
  pixels.show();
  randomSeed(esp_random()); // Arduino random(): used by libraries (WebSocket masks)
  rng::seedFromEntropy();   // the modes' generator (src/core/rng.h)
  timeInit();
  setCurrentIndexOnly(modeIndex(DEFAULT_MODE_KEY));
  loadPrefs();
  panellink::configure(BACKEND_URL, DEVICE_TOKEN, DEVICE_ID);

  Serial.println();
  Serial.println("8x8 WS2812B web matrix, ESP32-S3");
  Serial.print("DIN=GPIO");
  Serial.print(DATA_PIN);
  Serial.print("  brightness=");
  Serial.print(brightness);
  Serial.print(" (max ");
  Serial.print(MAX_BRIGHTNESS);
  Serial.print(")  panel cap=");
  Serial.print(MAX_PANEL_MA);
  Serial.print(" mA  modes=");
  Serial.println(modeCount());

  setMode(currentModeIndex());
  netBegin(WIFI_SSID, WIFI_PASSWORD);
}

void loop() {
  const uint32_t now = millis();
  netLoop(now);
  panellink::loop(now); // backend frames/commands (no-op while the link is off)
  maybeSave(now);
  switch (bootButton.update(now, digitalRead(BOOT_BUTTON_PIN) == LOW)) {
  case Button::SHORT:
    if (!session::killed()) show::start(show::lastScript());
    break;
  case Button::LONG:
    show::stop();
    break;
  default:
    break;
  }
  if (currentModeIs(mode_show)) {
    // The show has its own frame clock (src/show): frame k is due at k*33 ms,
    // so a take lasts exactly as long as its script, whatever the loop jitter.
    if (show::due(now)) {
      if (session::killed()) { // a persisted remote kill outranks the show
        clearIntended();
        pixels.clear();
      } else {
        drawFrame(now);
      }
      showLimited();
    }
  } else if (now - lastFrameAt >= FRAME_MS) {
    lastFrameAt = now;
    if (session::killed()) { // remote kill: dark until "resume"
      clearIntended();
      pixels.clear();
    } else {
      drawFrame(now);
    }
    showLimited();
  }
}
