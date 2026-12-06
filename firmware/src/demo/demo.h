// Demo mode: cycles through every demo-eligible mode.
#pragma once
#include "../modes/mode.h"

namespace demo {
const Mode *currentSubMode(); // nullptr when demo is not running
} // namespace demo
