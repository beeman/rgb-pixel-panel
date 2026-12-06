// Show mode hooks into the three games: start from a "mid-game" position and
// read out how the game is going. The game logic itself is untouched; these
// only set the starting state after reset() (see src/show/show.cpp) and expose
// counters (the sim uses them to tune and verify the built-in scripts).
#pragma once
#include <stdint.h>

namespace snake {
// id = starting length (3..40): a coiled snake lying along a boustrophedon path.
void showPreset(uint8_t id, uint32_t now);
uint8_t length(); // current length
} // namespace snake

namespace breakout {
// id = bricks left (1..24), scattered by the (seeded) rng.
void showPreset(uint8_t id, uint32_t now);
uint8_t bricksLeft();
bool won(); // wall cleared (the celebration is showing)
} // namespace breakout

namespace tetris {
// id = rows of garbage stacked at the bottom (1..6), each with a 2-3 cell gap.
void showPreset(uint8_t id, uint32_t now);
uint32_t linesCleared(); // lifetime counter; take deltas
bool toppedOut();        // the game-over flash is showing
} // namespace tetris
