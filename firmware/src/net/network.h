// Wi-Fi station with hotspot fallback, mDNS, and the web server lifecycle.
#pragma once
#include <Arduino.h>

extern bool apMode; // true = running our own hotspot (no internet, no NTP)

void netBegin(const char *ssid, const char *password); // non-blocking
void netLoop(uint32_t now);
String netSsid();
String netIp();
