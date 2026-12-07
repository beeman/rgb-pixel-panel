// Pins, panel size, power limits and timing constants shared by every module.
// Mode-specific tuning lives at the top of each mode's own .cpp file.
#pragma once
#include <stdint.h>

constexpr const char *FW_VERSION = "1.3.0";

// ---- Hardware ----------------------------------------------------------------
#ifndef PANEL_DATA_PIN
#define PANEL_DATA_PIN 4
#endif
constexpr uint8_t DATA_PIN =
    PANEL_DATA_PIN; // Matrix DIN (esp32-s3-n16r8: GPIO4, esp32-s3-supermini: GPIO13).
// Logical picture size. The layout code, the remote frame protocol, /api/frame
// and the page preview all follow these; the built-in modes' art (fonts,
// sprites, mazes) is drawn for 8x8. Max 255x255 (frames carry 1-byte sizes).
constexpr uint8_t WIDTH = 8;
constexpr uint8_t HEIGHT = 8;
constexpr uint16_t NUM_LEDS = (uint16_t)WIDTH * HEIGHT;

// Panel layout defaults (runtime-configurable from the page / API, saved in
// NVS). Diagnosed from video of Bee's panel: the LED chain zigzags
// (serpentine) and row 0 starts at the RIGHT edge (cable side), so the logical
// x axis must be flipped. See xy() in display.cpp for the exact pipeline.
constexpr bool DEFAULT_SERPENTINE = true;
constexpr uint16_t DEFAULT_ROTATE = 0; // 0, 90, 180, 270 (clockwise)
constexpr bool DEFAULT_FLIPX = true;
constexpr bool DEFAULT_COLMAJOR = false;

// ---- Power -------------------------------------------------------------------
constexpr uint8_t DEFAULT_BRIGHTNESS = 20;
// Hard cap on the brightness the web page can request (USB / 3V3 power).
// Per-build power knobs: pick them for the actual 5 V supply (README table).
// MAX_BRIGHTNESS is the hard cap (the page and the backend can only go lower);
// MAX_PANEL_MA is the current limiter's budget (estimated MA_PER_CHANNEL per
// channel at full value).
constexpr uint8_t MAX_BRIGHTNESS = 80;
// Panel current cap (see showLimited()).
constexpr uint16_t MAX_PANEL_MA = 400;
constexpr uint8_t MA_PER_CHANNEL = 20;

// ---- Wi-Fi / network ---------------------------------------------------------
constexpr uint32_t WIFI_TIMEOUT_MS = 15000;
constexpr const char *HOSTNAME = "rgb-pixel-panel"; // -> rgb-pixel-panel.local
// Hotspot name is AP_SSID_PREFIX + the last 4 hex digits of the MAC (matches the
// end of the rpp-<mac> device id), e.g. "RGB-Pixel-Panel-42C0".
constexpr const char *AP_SSID_PREFIX = "RGB-Pixel-Panel-";
constexpr const char *AP_PASSWORD = "matrix123"; // "" = open network (min 8 chars otherwise)
// Binary clock time source: Bogota, UTC-5, no DST (POSIX TZ sign is inverted).
constexpr const char *TIME_ZONE = "<-05>5";
constexpr const char *NTP_SERVER_1 = "pool.ntp.org";
constexpr const char *NTP_SERVER_2 = "time.google.com";

// ---- Rendering / UI ----------------------------------------------------------
constexpr const char *DEFAULT_MODE_KEY = "rainbow"; // first boot, before NVS has a mode
constexpr uint8_t MAX_COLORS = 8;                   // palette size (one stripe per row max)
constexpr uint32_t FRAME_MS = 33;                   // ~30 fps render cadence

constexpr uint8_t MAX_TEXT = 64;
constexpr uint8_t FONT_W = 5;
constexpr uint8_t FONT_H = 7;
constexpr uint8_t FONT_GAP = 1;
constexpr uint32_t TEXT_SCROLL_MS = 80; // ms per pixel, right-to-left

constexpr uint32_t SAVE_DEBOUNCE_MS = 2000;
constexpr uint16_t LIFE_MAX_GEN = 80;
constexpr uint32_t LIFE_STEP_MS = 200;
constexpr uint8_t LIFE_HIST = 12;

// ---- Demo mode ---------------------------------------------------------------
constexpr uint16_t DEMO_DEFAULT_SECONDS = 30;
constexpr uint16_t DEMO_MIN_SECONDS = 5;
constexpr uint16_t DEMO_MAX_SECONDS = 300;
// A game that ends early (snake dies, breakout cleared, ...) stays on screen
// this long before demo moves on.
constexpr uint32_t DEMO_FINISH_PAUSE_MS = 1500;

// ---- Remote link (protocol panel.v1, see backend/PROTOCOL.md) ---------------
// Backend URL / device id / token come from secrets.h (BACKEND_URL,
// DEVICE_ID, DEVICE_TOKEN); /api/set?remote_url=... overrides the URL (NVS).
constexpr uint8_t REMOTE_URL_MAX = 128;
// Managed policy: while a backend session is live, local /api/set changes of
// mode / color(s) / text / demo get 409 "managed by remote" (layout,
// brightness and time still work; /api/set?managed=0 releases until the next
// reconnect). Set to false to let local changes always win.
constexpr bool REMOTE_MANAGED_POLICY = true;
