#include "state.h"
#include <Arduino.h>

uint8_t brightness = DEFAULT_BRIGHTNESS;
uint32_t palette[MAX_COLORS];
uint8_t paletteCount = 0;
char scrollText[MAX_TEXT + 1] = "Hello";
uint16_t demoSeconds = DEMO_DEFAULT_SECONDS;

char remoteUrl[REMOTE_URL_MAX + 1] = "";
bool remoteEnabled = true;

uint32_t lastFrameAt = 0;

bool saveSuspended = false;
bool prefsDirty = false;
uint32_t lastChangeAt = 0;

void markDirty() {
  prefsDirty = true;
  lastChangeAt = millis();
}
