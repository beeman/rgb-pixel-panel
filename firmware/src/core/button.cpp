#include "button.h"

Button::Event Button::update(uint32_t now, bool pressedRaw) {
  if (pressedRaw != raw) { // pin moved: restart the stability timer
    raw = pressedRaw;
    rawSince = now;
  }
  const bool settled = (int32_t)(now - rawSince) >= (int32_t)DEBOUNCE_MS;
  if (!armed) {
    // Arm only after the boot window, with the button seen released and stable.
    if (!raw && settled && (int32_t)(now - bootAt) >= (int32_t)ARM_MS &&
        (int32_t)(now - rawSince) >= (int32_t)ARM_RELEASED_MS) {
      armed = true;
      stable = false;
    }
    return NONE;
  }
  if (settled && raw != stable) { // a debounced edge
    stable = raw;
    if (stable) {
      pressedAt = now;
      longFired = false;
    } else if (!longFired) {
      return SHORT;
    }
  }
  if (stable && !longFired && (int32_t)(now - pressedAt) >= (int32_t)LONG_MS) {
    longFired = true;
    return LONG;
  }
  return NONE;
}
