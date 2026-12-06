// Pixel buffer, logical-to-chain mapping (panel layout) and the current limiter.
#pragma once
#include <Adafruit_NeoPixel.h>
#include "config.h"

extern Adafruit_NeoPixel pixels;

// Panel layout (see xy()); saved in NVS by settings.cpp.
extern bool layoutSerpentine;
extern uint16_t layoutRotate;
extern bool layoutFlipX;
extern bool layoutColMajor;

uint16_t xy(uint8_t x, uint8_t y);        // logical (0,0)=top-left -> strip index
void setXY(int x, int y, uint32_t color); // bounds-checked
void showLimited();                       // scale to MAX_PANEL_MA, then show()
uint32_t rgb(uint32_t c);                 // 0xRRGGBB -> strip color
uint32_t scaleRGB(uint8_t r, uint8_t g, uint8_t b, uint8_t s);
uint32_t foregroundColor();               // first palette color, or white
void setBrightnessClamped(int requested); // clamps to 0..MAX_BRIGHTNESS

// Remote link support.
extern uint8_t intendedRgb[NUM_LEDS * 3]; // logical RGB the modes asked for (pre-brightness)
void clearIntended();                     // drawFrame() calls this before each mode
extern uint8_t remoteBrightnessCap;       // backend brightnessCap (255 = none)
uint8_t effectiveBrightness();            // min(brightness, remoteBrightnessCap)
void setRemoteBrightnessCap(uint8_t cap);
extern uint16_t panelMa; // estimated LED current of the last frame
