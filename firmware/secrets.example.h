// Copy this file to secrets.h and fill in your Wi-Fi (2.4 GHz only).
// secrets.h is gitignored, so it never gets committed.
// Leave WIFI_SSID empty to always start the "RGB-Pixel-Panel-XXXX" hotspot instead.
#pragma once
#define WIFI_SSID "your-network-name"
#define WIFI_PASSWORD "your-wifi-password"

// ---- Backend link (optional; protocol panel.v1, see ../backend) ----
// Leave BACKEND_URL out (or "") and the link stays off: the firmware behaves
// exactly as before. You can also set/override the URL later from the page
// or with /api/set?remote_url=ws://<host>:8787/v1/device (saved in NVS).
// #define BACKEND_URL "ws://192.168.1.50:8787/v1/device"    // the repo's backend/ on your LAN
// #define BACKEND_URL "wss://your-server.example/v1/device" // your own server over TLS
//
// Sent as "Authorization: Bearer <token>" on the WebSocket upgrade, never in
// the URL. Default when not defined: "dev-token" (backend/.env.example uses
// the same). Set your own token for anything beyond a trusted LAN.
// #define DEVICE_TOKEN "your-device-token"
//
// Default: "rpp-" + the board's MAC.
// #define DEVICE_ID "panel-01"
