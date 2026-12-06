// BOOT button (GPIO0, active low) debounce + press classification. Pure logic
// (no Arduino calls) so tests/sim.cpp can drive it with a scripted pin.
//
// - Ignores everything until the pin has been seen released for a while AND
//   ARM_MS have passed since begin(): holding BOOT during reset (strapping /
//   download mode) never counts as a press.
// - A press is real after it stays stable for DEBOUNCE_MS.
// - Released before LONG_MS  -> SHORT (reported on release).
// - Still held at LONG_MS    -> LONG (reported once, at that moment; the
//   release after it reports nothing).
#pragma once
#include <stdint.h>

class Button {
public:
  enum Event : uint8_t { NONE, SHORT, LONG };
  static const uint32_t DEBOUNCE_MS = 40;
  static const uint32_t ARM_MS = 1500;
  static const uint32_t ARM_RELEASED_MS = 100;
  static const uint32_t LONG_MS = 1000;

  void begin(uint32_t now) {
    bootAt = now;
    armed = false;
    stable = false;
    raw = false;
    rawSince = now;
    pressedAt = 0;
    longFired = false;
  }
  // pressedRaw: true while the pin reads low. Call every loop iteration.
  Event update(uint32_t now, bool pressedRaw);
  bool isArmed() const { return armed; }

private:
  uint32_t bootAt = 0, rawSince = 0, pressedAt = 0, releasedSince = 0;
  bool raw = false, stable = false, armed = false, longFired = false;
};
