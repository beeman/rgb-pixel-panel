// Scrolling text: shared helpers used by the web API and NVS loader.
#pragma once
#include <Arduino.h>

// Keep printable ASCII only, truncate to MAX_TEXT, restart the scroll.
void setScrollText(const String &s);

// Show mode: exact scroll speed in ms per pixel (0 = the normal speed).
void setTextSpeed(uint16_t msPerPixel);
