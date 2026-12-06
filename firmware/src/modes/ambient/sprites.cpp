// Animated sprites: 8x8 icons with 2-4 frames, shown SPRITE_MS each in turn:
// beating heart, ghost, bouncing mushroom, sun, cloud, rain, smiley, blinking
// eyes. The art is stored as 2 bits per pixel (16 bytes per frame, PROGMEM):
// 0 = off, 1..3 = the sprite's three palette colors. Each sprite plays an
// index sequence over its frames, so a frame can be held or repeated.
// Eye whites are a dim grey on purpose (the only "near white" in this mode).
#include "../mode.h"

namespace sprites {

static const uint32_t SPRITE_MS = 4000;

struct Sprite {
  const uint16_t *frames; // nframes * 8 rows; pixel x occupies bits (14 - 2x)
  uint8_t nframes;
  const uint8_t *seq; // frame index sequence
  uint8_t seqLen;
  uint16_t frameMs;
  uint8_t pal[3][3]; // colors for pixel values 1..3
};

// ---- Art (generated from ASCII; the ASCII is in the comments) ---------------

// heart
//   frame 0: .11..11. 12111111 11111111 11111111 .111111. ..1111.. ...11... ........
//   frame 1: ........ ..1..1.. .111111. .111111. ..1111.. ...11... ........ ........
static const uint16_t HEART_F[] PROGMEM = {0x1414, 0x6555, 0x5555, 0x5555, 0x1554, 0x0550,
                                           0x0140, 0x0000, 0x0000, 0x0410, 0x1554, 0x1554,
                                           0x0550, 0x0140, 0x0000, 0x0000};
static const uint8_t HEART_S[] PROGMEM = {0, 1, 0, 1, 1, 1};

// ghost
//   frame 0: ..1111.. .111111. 12211221 13211321 11111111 11111111 11111111 1.11.11.
//   frame 1: ..1111.. .111111. 12211221 13211321 11111111 11111111 11111111 .11.11.1
static const uint16_t GHOST_F[] PROGMEM = {0x0550, 0x1554, 0x6969, 0x7979, 0x5555, 0x5555,
                                           0x5555, 0x4514, 0x0550, 0x1554, 0x6969, 0x7979,
                                           0x5555, 0x5555, 0x5555, 0x1451};
static const uint8_t GHOST_S[] PROGMEM = {0, 1};

// mushroom
//   frame 0: ..1111.. .112211. 11111111 12211221 11111111 ..3333.. ..3333.. ..3333..
//   frame 1: ........ ..1111.. .112211. 11111111 12211221 11111111 ..3333.. ..3333..
static const uint16_t MUSHROOM_F[] PROGMEM = {0x0550, 0x1694, 0x5555, 0x6969, 0x5555, 0x0FF0,
                                              0x0FF0, 0x0FF0, 0x0000, 0x0550, 0x1694, 0x5555,
                                              0x6969, 0x5555, 0x0FF0, 0x0FF0};
static const uint8_t MUSHROOM_S[] PROGMEM = {0, 0, 1};

// sun
//   frame 0: ...22... ........ ..1111.. 2.1111.2 2.1111.2 ..1111.. ........ ...22...
//   frame 1: 2......2 .2....2. ..1111.. ..1111.. ..1111.. ..1111.. .2....2. 2......2
static const uint16_t SUN_F[] PROGMEM = {0x0280, 0x0000, 0x0550, 0x8552, 0x8552, 0x0550,
                                         0x0000, 0x0280, 0x8002, 0x2008, 0x0550, 0x0550,
                                         0x0550, 0x0550, 0x2008, 0x8002};
static const uint8_t SUN_S[] PROGMEM = {0, 1};

// cloud
//   frame 0: ........ ...111.. ..11111. .1111111 11111111 .222222. ........ ........
//   frame 1: ........ ..111... .11111.. 1111111. 1111111. 222222.. ........ ........
static const uint16_t CLOUD_F[] PROGMEM = {0x0000, 0x0150, 0x0554, 0x1555, 0x5555, 0x2AA8,
                                           0x0000, 0x0000, 0x0000, 0x0540, 0x1550, 0x5554,
                                           0x5554, 0xAAA0, 0x0000, 0x0000};
static const uint8_t CLOUD_S[] PROGMEM = {0, 1};

// rain
//   frame 0: ..1111.. .111111. 11111111 .2...... ......2. ....2... ........ ........
//   frame 1: ..1111.. .111111. 11111111 ........ .2...... ......2. ....2... ........
//   frame 2: ..1111.. .111111. 11111111 ....2... ........ .2...... ......2. ........
//   frame 3: ..1111.. .111111. 11111111 ......2. ....2... ........ .2...... ........
static const uint16_t RAIN_F[] PROGMEM = {
    0x0550, 0x1554, 0x5555, 0x2000, 0x0008, 0x0080, 0x0000, 0x0000, 0x0550, 0x1554, 0x5555,
    0x0000, 0x2000, 0x0008, 0x0080, 0x0000, 0x0550, 0x1554, 0x5555, 0x0080, 0x0000, 0x2000,
    0x0008, 0x0000, 0x0550, 0x1554, 0x5555, 0x0008, 0x0080, 0x0000, 0x2000, 0x0000};
static const uint8_t RAIN_S[] PROGMEM = {0, 1, 2, 3};

// smiley
//   frame 0: ..1111.. .111111. 11011011 11111111 10111101 11000011 .111111. ..1111..
//   frame 1: ..1111.. .111111. 11011011 11111111 11000011 11000011 .111111. ..1111..
//   frame 2: ..1111.. .111111. 11111011 11111111 10111101 11022011 .111111. ..1111..
static const uint16_t SMILEY_F[] PROGMEM = {
    0x0550, 0x1554, 0x5145, 0x5555, 0x4551, 0x5005, 0x1554, 0x0550, 0x0550, 0x1554, 0x5145, 0x5555,
    0x5005, 0x5005, 0x1554, 0x0550, 0x0550, 0x1554, 0x5545, 0x5555, 0x4551, 0x5285, 0x1554, 0x0550};
static const uint8_t SMILEY_S[] PROGMEM = {0, 0, 0, 1, 0, 0, 2, 2, 0};

// eyes
//   frame 0: ........ ........ .2....2. 222..222 232..232 222..222 .2....2. ........
//   frame 1: ........ ........ ........ ........ 222..222 232..232 ........ ........
//   frame 2: ........ ........ ........ ........ 333..333 ........ ........ ........
//   frame 3: ........ ........ .2....2. 222..222 223..223 222..222 .2....2. ........
static const uint16_t EYES_F[] PROGMEM = {
    0x0000, 0x0000, 0x2008, 0xA82A, 0xB82E, 0xA82A, 0x2008, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0xA82A, 0xB82E, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0xFC3F, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x2008, 0xA82A, 0xAC2B, 0xA82A, 0x2008, 0x0000};
static const uint8_t EYES_S[] PROGMEM = {0, 0, 0, 0, 1, 2, 1, 0, 0, 3, 3, 3, 0};

static const Sprite SPRITES[] = {
    {HEART_F, 2, HEART_S, 6, 170, {{255, 0, 40}, {255, 0, 150}, {0, 0, 0}}},
    {GHOST_F, 2, GHOST_S, 2, 300, {{255, 0, 150}, {150, 150, 150}, {0, 60, 255}}},
    {MUSHROOM_F, 2, MUSHROOM_S, 3, 260, {{255, 0, 0}, {255, 150, 0}, {255, 170, 60}}},
    {SUN_F, 2, SUN_S, 2, 400, {{255, 170, 0}, {255, 60, 0}, {0, 0, 0}}},
    {CLOUD_F, 2, CLOUD_S, 2, 550, {{40, 110, 255}, {0, 60, 255}, {0, 0, 0}}},
    {RAIN_F, 4, RAIN_S, 4, 140, {{40, 110, 255}, {0, 230, 255}, {0, 0, 0}}},
    {SMILEY_F, 3, SMILEY_S, 9, 330, {{255, 170, 0}, {255, 0, 40}, {0, 0, 0}}},
    {EYES_F, 4, EYES_S, 13, 180, {{0, 0, 0}, {150, 150, 150}, {0, 60, 255}}},
};

static const uint8_t NSPRITES = sizeof(SPRITES) / sizeof(SPRITES[0]);

uint8_t cur;
uint32_t shownAt, frameAt;
uint8_t seqPos;
uint32_t shown = 0; // sprites displayed (stats for the sim)

// Color of pixel (x,y) of frame `f` of sprite `s`; 0 = off.
uint32_t pixelOf(const Sprite &s, uint8_t f, uint8_t x, uint8_t y) {
  const uint16_t row = pgm_read_word(&s.frames[f * 8 + y]);
  const uint8_t v = (row >> (14 - 2 * x)) & 3;
  return v ? pixels.Color(s.pal[v - 1][0], s.pal[v - 1][1], s.pal[v - 1][2]) : 0;
}

void reset(uint32_t now) {
  cur = random(NSPRITES);
  shownAt = frameAt = now;
  seqPos = 0;
  shown++;
}

void draw(uint32_t now) {
  if (now - shownAt >= SPRITE_MS) {
    cur = (cur + 1) % NSPRITES;
    shownAt = frameAt = now;
    seqPos = 0;
    shown++;
  }
  const Sprite &s = SPRITES[cur];
  if (now - frameAt >= s.frameMs) {
    frameAt = now;
    seqPos = (seqPos + 1) % s.seqLen;
  }
  const uint8_t f = pgm_read_byte(&s.seq[seqPos]);
  for (uint8_t y = 0; y < HEIGHT; y++)
    for (uint8_t x = 0; x < WIDTH; x++) setXY(x, y, pixelOf(s, f, x, y));
}
} // namespace sprites

extern const Mode mode_sprites = {"sprites",      "Sprites",     GROUP_AMBIENT, true,
                                  sprites::reset, sprites::draw, nullptr,       nullptr};
