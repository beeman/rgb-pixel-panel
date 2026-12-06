#include "display.h"
#include "state.h"

Adafruit_NeoPixel pixels(NUM_LEDS, DATA_PIN, NEO_GRB + NEO_KHZ800);

bool layoutSerpentine = DEFAULT_SERPENTINE;
uint16_t layoutRotate = DEFAULT_ROTATE;
bool layoutFlipX = DEFAULT_FLIPX;
bool layoutColMajor = DEFAULT_COLMAJOR;

// The ONE mapping from logical coordinates to a strip index. Logical (0,0) is
// the top-left of the picture, x grows right, y grows down. Pipeline:
//   1. rotate the picture 0/90/180/270 degrees clockwise on the panel
//   2. optionally mirror it horizontally (flipx)
//   3. map panel-grid (px,py) to the chain index:
//        row-major:    index = py*8 + px      (colmajor: px*8 + py)
//        serpentine:   every other line of the chain runs backwards
// Returns 0 for out-of-range input; callers go through setXY() which also
// bounds-checks.
uint16_t xy(uint8_t x, uint8_t y) {
  if (x >= WIDTH || y >= HEIGHT) {
    return 0;
  }
  // Panel size as seen after rotating (90/270 swap the axes; for a square
  // panel nothing changes).
  const bool sideways = (layoutRotate == 90 || layoutRotate == 270);
  const uint8_t pw = sideways ? HEIGHT : WIDTH;
  const uint8_t ph = sideways ? WIDTH : HEIGHT;
  uint8_t px, py;
  switch (layoutRotate) {
  case 90:
    px = pw - 1 - y;
    py = x;
    break;
  case 180:
    px = pw - 1 - x;
    py = ph - 1 - y;
    break;
  case 270:
    px = y;
    py = ph - 1 - x;
    break;
  default:
    px = x;
    py = y;
    break;
  }
  if (layoutFlipX) {
    px = pw - 1 - px;
  }
  uint8_t line, pos, lineLen; // which chain line, position along it, line length
  if (layoutColMajor) {
    line = px;
    pos = py;
    lineLen = ph;
  } else {
    line = py;
    pos = px;
    lineLen = pw;
  }
  if (layoutSerpentine && (line & 1)) {
    pos = lineLen - 1 - pos;
  }
  return (uint16_t)line * lineLen + pos;
}

// Intended colors (before brightness and the limiter), logical row-major RGB.
// Cleared by drawFrame() before each mode draws; used by FRAME_REPORT and
// /api/frame. Every mode writes through setXY() (tests/sim checks this).
uint8_t intendedRgb[NUM_LEDS * 3];
uint8_t remoteBrightnessCap = 255;
uint16_t panelMa = 0;

void clearIntended() {
  memset(intendedRgb, 0, sizeof(intendedRgb));
}

void setXY(int x, int y, uint32_t color) {
  if (x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT) {
    return;
  }
  uint8_t *p = intendedRgb + ((uint16_t)y * WIDTH + x) * 3;
  p[0] = (uint8_t)(color >> 16);
  p[1] = (uint8_t)(color >> 8);
  p[2] = (uint8_t)color;
  pixels.setPixelColor(xy((uint8_t)x, (uint8_t)y), color);
}

// Scale the (brightness-applied) buffer down if the estimated current would
// exceed MAX_PANEL_MA, then show(). All modes redraw every frame.
void showLimited() {
  uint8_t *buf = pixels.getPixels();
  const uint16_t nbytes = NUM_LEDS * 3;
  uint32_t sum = 0;
  for (uint16_t i = 0; i < nbytes; i++) {
    sum += buf[i];
  }
  const uint32_t ma = (sum * MA_PER_CHANNEL) / 255UL;
  if (ma > MAX_PANEL_MA && ma > 0) {
    for (uint16_t i = 0; i < nbytes; i++) {
      buf[i] = (uint8_t)((uint32_t)buf[i] * MAX_PANEL_MA / ma);
    }
  }
  panelMa = (uint16_t)(ma > MAX_PANEL_MA ? MAX_PANEL_MA : ma);
  pixels.show();
}

uint32_t rgb(uint32_t c) { // 0xRRGGBB -> strip color
  return pixels.Color((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF);
}

uint32_t scaleRGB(uint8_t r, uint8_t g, uint8_t b, uint8_t s) {
  return pixels.Color((uint16_t)r * s / 255, (uint16_t)g * s / 255, (uint16_t)b * s / 255);
}

uint32_t foregroundColor() {
  return paletteCount ? rgb(palette[0]) : pixels.Color(255, 255, 255);
}

void setBrightnessClamped(int requested) {
  if (requested < 0) requested = 0;
  if (requested > 255) requested = 255;
  brightness = requested > MAX_BRIGHTNESS ? MAX_BRIGHTNESS : (uint8_t)requested;
  pixels.setBrightness(effectiveBrightness());
}

uint8_t effectiveBrightness() {
  return brightness < remoteBrightnessCap ? brightness : remoteBrightnessCap;
}

void setRemoteBrightnessCap(uint8_t cap) {
  remoteBrightnessCap = cap;
  pixels.setBrightness(effectiveBrightness());
}
