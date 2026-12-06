// User-visible settings shared by the modes, the web API and NVS.
#pragma once
#include <stdint.h>
#include "config.h"

extern uint8_t brightness;           // applied value (already clamped)
extern uint32_t palette[MAX_COLORS]; // 0xRRGGBB
extern uint8_t paletteCount;         // 0 = none selected
extern char scrollText[MAX_TEXT + 1];
extern uint16_t demoSeconds; // seconds per demo sub-mode (5..300)

extern char remoteUrl[REMOTE_URL_MAX + 1]; // NVS override of BACKEND_URL ("" = use secrets.h)
extern bool remoteEnabled;                 // remote link switch (default on; off = never connect)

extern uint32_t lastFrameAt; // loop() frame timer; 0 = draw now

extern bool saveSuspended; // show mode borrows palette/text: never write NVS meanwhile
extern bool prefsDirty;
extern uint32_t lastChangeAt;
void markDirty(); // schedule a debounced NVS save
