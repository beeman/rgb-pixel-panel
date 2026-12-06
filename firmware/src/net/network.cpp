#include "network.h"
#include <ESPmDNS.h>
#include <WiFi.h>
#include "../core/config.h"
#include "../web/server.h"
#include "ntp.h"
#include "../remote/link.h"

enum NetState : uint8_t { NET_CONNECTING, NET_READY };
static NetState netState = NET_CONNECTING;
bool apMode = false;
static uint32_t netStartedAt = 0;
static uint32_t lastNetPrintAt = 0;

// "RGB-Pixel-Panel-XXXX": prefix + last two MAC bytes, so panels don't collide.
static String apSsid() {
  const uint64_t mac = ESP.getEfuseMac();
  char b[8];
  snprintf(b, sizeof(b), "%02X%02X", (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
  return String(AP_SSID_PREFIX) + b;
}

String netSsid() {
  return apMode ? apSsid() : WiFi.SSID();
}
String netIp() {
  return (apMode ? WiFi.softAPIP() : WiFi.localIP()).toString();
}

static void startAP() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSsid().c_str(), strlen(AP_PASSWORD) ? AP_PASSWORD : nullptr);
  apMode = true;
}

static void printNet() {
  Serial.print("Mode: ");
  Serial.print(apMode ? "AP hotspot" : "Wi-Fi station");
  Serial.print("  SSID: ");
  Serial.print(netSsid());
  if (apMode && strlen(AP_PASSWORD)) {
    Serial.print("  password: ");
    Serial.print(AP_PASSWORD);
  }
  Serial.print("  IP: ");
  Serial.print(netIp());
  Serial.print("  http://");
  Serial.print(HOSTNAME);
  Serial.println(".local");
}

static void startServices() {
  if (MDNS.begin(HOSTNAME)) {
    MDNS.addService("http", "tcp", 80);
  } else {
    Serial.println("mDNS failed to start");
  }
  webBegin();
  if (!apMode) {
    timeStartNtp();     // hotspot has no internet: the clock waits (or the page sets it)
    panellink::start(); // backend link (idle unless BACKEND_URL/remote_url + token are set)
  }
  netState = NET_READY;
  lastNetPrintAt = millis();
  printNet();
}

void netBegin(const char *ssid, const char *password) {
  WiFi.setHostname(HOSTNAME);
  netStartedAt = millis();
  if (strlen(ssid) == 0) {
    Serial.println("No WIFI_SSID in secrets.h, starting hotspot");
    startAP();
    startServices();
  } else {
    Serial.print("Connecting to Wi-Fi \"");
    Serial.print(ssid);
    Serial.println("\" ...");
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);
  }
}

void netLoop(uint32_t now) {
  if (netState == NET_CONNECTING) {
    if (WiFi.status() == WL_CONNECTED) {
      apMode = false;
      startServices();
    } else if (now - netStartedAt >= WIFI_TIMEOUT_MS) {
      Serial.println("Wi-Fi connect timed out, starting hotspot");
      startAP();
      startServices();
    }
    return;
  }
  webLoop();
  if (now - lastNetPrintAt >= 15000) {
    lastNetPrintAt = now;
    printNet();
  }
}
