// Scrolling ECG: a bright pulse line sweeps left to right, one column per
// sample, redrawing a heartbeat (P wave, QRS spike, T wave) with a fading
// trail behind the head. The line is red or green and switches color every
// few seconds. Vertical jumps between samples are filled in so the QRS spike
// is one connected stroke.
#include "../mode.h"

namespace ecg {

static const uint32_t SAMPLE_MS = 85;
static const uint32_t COLOR_SWITCH_MS = 9000;
static const uint8_t BEAT_LEN = 12;
// Row for each sample of one beat (0 = top). Baseline row 4.
static const int8_t BEAT[BEAT_LEN] = {4, 4, 3, 4, 5, 0, 7, 4, 3, 3, 4, 4};

int8_t lo[WIDTH], hi[WIDTH]; // vertical extent drawn in each column (-1 = empty)
uint8_t head;                // column being written
uint8_t beatIdx;
int8_t prevY;
bool green;
uint32_t last, colorAt;

void reset(uint32_t now) {
  for (uint8_t i = 0; i < WIDTH; i++) lo[i] = hi[i] = -1;
  head = 0;
  beatIdx = 0;
  prevY = 4;
  green = random(2);
  last = colorAt = now;
}

void sample() {
  const int8_t y = BEAT[beatIdx];
  beatIdx = (beatIdx + 1) % BEAT_LEN;
  lo[head] = (y < prevY ? y : prevY);
  hi[head] = (y > prevY ? y : prevY);
  prevY = y;
  head = (head + 1) % WIDTH;
  lo[head] = hi[head] = -1; // erase the column the head will enter next
}

void draw(uint32_t now) {
  while (now - last >= SAMPLE_MS) {
    last += SAMPLE_MS;
    if (now - last > 500) last = now;
    sample();
  }
  if (now - colorAt >= COLOR_SWITCH_MS) {
    colorAt = now;
    green = !green;
  }
  pixels.clear();
  const uint8_t newest = (head + WIDTH - 1) % WIDTH; // last written column
  for (uint8_t x = 0; x < WIDTH; x++) {
    if (lo[x] < 0) continue;
    const uint8_t age = (newest + WIDTH - x) % WIDTH; // 0 = head
    const uint8_t v = 255 - age * 32;
    const uint32_t c = green ? scaleRGB(0, 255, 30, v) : scaleRGB(255, 0, 20, v);
    for (int8_t y = lo[x]; y <= hi[x]; y++) setXY(x, y, c);
  }
}
} // namespace ecg

extern const Mode mode_ecg = {"ecg",      "ECG",     GROUP_EFFECTS, true,
                              ecg::reset, ecg::draw, nullptr,       nullptr};
