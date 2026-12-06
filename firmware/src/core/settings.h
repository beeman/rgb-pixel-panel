// Persist settings in NVS (Preferences namespace "matrix").
// Keys: mode, bright, ncol, pal, text, serp, rot, flipx, colmaj, demosec,
//       rurl (backend URL override), ren (remote link on/off), killed.
#pragma once
#include <stdint.h>

extern bool remoteKilledAtBoot; // "killed" as loaded by loadPrefs()

void loadPrefs();             // at boot, before setMode()
void maybeSave(uint32_t now); // debounced: saves SAVE_DEBOUNCE_MS after the last change
void saveKilled(bool killed); // immediate write (panel.v1 kill persistence)
