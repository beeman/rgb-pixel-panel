// Binary clock time helpers (shared with the web API).
#pragma once
#include <time.h>

namespace clockmode {
// Returns the current epoch seconds. Points at time() on the board; the
// off-device sim swaps it to test the "no time yet" state.
extern time_t (*timeSource)();
bool timeValid(); // true once NTP (or the page, on the hotspot) has set the clock
} // namespace clockmode
