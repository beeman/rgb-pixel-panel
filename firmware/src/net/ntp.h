// Wall-clock time for the binary clock: Bogota TZ, NTP when on Wi-Fi.
#pragma once
#include <stdint.h>

void timeInit();                   // set TZ at boot (works offline too)
void timeStartNtp();               // call once the station has an IP
void timeSetEpoch(uint32_t epoch); // manual set (from the page in hotspot mode)
