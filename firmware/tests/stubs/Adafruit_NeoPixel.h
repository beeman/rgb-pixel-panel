// Strip model for the sim: records the final 0xRRGGBB color of each chain
// index. Color/ColorHSV/gamma32 match the real library (static, same math,
// official gamma8 table) so color stats match what the panel shows.
#pragma once
#include <cassert>
#include <cstdint>
#include <cstring>

#define NEO_GRB 0
#define NEO_KHZ800 0

class Adafruit_NeoPixel {
public:
  uint32_t buf[64];
  uint8_t raw[64 * 3];
  Adafruit_NeoPixel(uint16_t, int16_t, int) { clear(); }
  void begin() {}
  static uint32_t Color(uint8_t r, uint8_t g, uint8_t b) {
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
  }
  static uint32_t ColorHSV(uint16_t hue, uint8_t sat = 255, uint8_t val = 255) {
    uint8_t r, g, b;
    hue = (uint16_t)(((uint32_t)hue * 1530UL + 32768UL) / 65536UL);
    if (hue < 510) {
      b = 0;
      if (hue < 255) {
        r = 255;
        g = (uint8_t)hue;
      } else {
        r = (uint8_t)(510 - hue);
        g = 255;
      }
    } else if (hue < 1020) {
      r = 0;
      if (hue < 765) {
        g = 255;
        b = (uint8_t)(hue - 510);
      } else {
        g = (uint8_t)(1020 - hue);
        b = 255;
      }
    } else if (hue < 1530) {
      g = 0;
      if (hue < 1275) {
        r = (uint8_t)(hue - 1020);
        b = 255;
      } else {
        r = 255;
        b = (uint8_t)(1530 - hue);
      }
    } else {
      r = 255;
      g = b = 0;
    }
    uint32_t v1 = 1 + val;
    uint16_t s1 = 1 + sat;
    uint8_t s2 = 255 - sat;
    r = ((((r * s1) >> 8) + s2) * v1) >> 8;
    g = ((((g * s1) >> 8) + s2) * v1) >> 8;
    b = ((((b * s1) >> 8) + s2) * v1) >> 8;
    return Color(r, g, b);
  }
  static uint32_t gamma32(uint32_t c) {
    return Color(gamma8((c >> 16) & 0xFF), gamma8((c >> 8) & 0xFF), gamma8(c & 0xFF));
  }
  static uint8_t gamma8(uint8_t x) {
    static const uint8_t G[256] = {
        0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
        0,   0,   0,   0,   0,   0,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,
        1,   1,   1,   1,   1,   2,   2,   2,   2,   2,   2,   2,   2,   3,   3,   3,   3,   3,
        3,   3,   4,   4,   4,   4,   4,   5,   5,   5,   5,   6,   6,   6,   6,   7,   7,   7,
        7,   8,   8,   8,   9,   9,   9,   10,  10,  10,  11,  11,  11,  12,  12,  13,  13,  13,
        14,  14,  15,  15,  16,  16,  17,  17,  18,  18,  19,  19,  20,  20,  21,  21,  22,  22,
        23,  24,  24,  25,  25,  26,  27,  27,  28,  29,  29,  30,  31,  32,  32,  33,  34,  35,
        35,  36,  37,  38,  39,  39,  40,  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  50,
        51,  52,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  64,  66,  67,  68,  69,  70,
        72,  73,  74,  75,  77,  78,  79,  81,  82,  83,  85,  86,  87,  89,  90,  92,  93,  95,
        96,  98,  99,  101, 102, 104, 105, 107, 109, 110, 112, 114, 115, 117, 119, 120, 122, 124,
        126, 127, 129, 131, 133, 135, 137, 138, 140, 142, 144, 146, 148, 150, 152, 154, 156, 158,
        160, 162, 164, 167, 169, 171, 173, 175, 177, 180, 182, 184, 186, 189, 191, 193, 196, 198,
        200, 203, 205, 208, 210, 213, 215, 218, 220, 223, 225, 228, 231, 233, 236, 239, 241, 244,
        247, 249, 252, 255};
    return G[x];
  }
  void clear() { memset(buf, 0, sizeof(buf)); }
  void fill(uint32_t c) {
    for (auto &p : buf) p = c;
  }
  void setPixelColor(uint16_t i, uint32_t c) {
    assert(i < 64);
    buf[i] = c;
  }
  uint8_t *getPixels() { return raw; }
  void show() {}
  void setBrightness(uint8_t) {}
};
