// Calibrate: asymmetric test picture for the panel layout settings.
#include "../mode.h"

namespace calibrate {
// Asymmetric test picture. Correct layout: red pixel top-left, green top-right,
// blue bottom-left, and a white arrow pointing UP in the top-left area.
void drawCalibrate() {
  pixels.clear();
  const uint32_t arrow = pixels.Color(255, 255, 255);
  setXY(2, 1, arrow); //   .
  setXY(1, 2, arrow); //  ...
  setXY(2, 2, arrow);
  setXY(3, 2, arrow);
  setXY(2, 3, arrow);                   //   .
  setXY(2, 4, arrow);                   //   .
  setXY(2, 5, arrow);                   //   .
  setXY(0, 0, pixels.Color(255, 0, 0)); // top-left: red
  setXY(7, 0, pixels.Color(0, 255, 0)); // top-right: green
  setXY(0, 7, pixels.Color(0, 0, 255)); // bottom-left: blue
}

void draw(uint32_t) {
  drawCalibrate();
}
} // namespace calibrate

extern const Mode mode_calibrate = {"calibrate", "Calibrate",     GROUP_TOOLS, false,
                                    nullptr,     calibrate::draw, nullptr,     nullptr};
