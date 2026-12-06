#include "ntp.h"
#include <Arduino.h>
#include <sys/time.h>
#include <time.h>
#include "../core/config.h"

void timeInit() {
  setenv("TZ", TIME_ZONE, 1);
  tzset();
}

void timeStartNtp() {
  // Non-blocking: SNTP syncs in the background (lwIP), re-syncing hourly.
  configTzTime(TIME_ZONE, NTP_SERVER_1, NTP_SERVER_2);
  Serial.println("NTP started (pool.ntp.org, TZ <-05>5 = Bogota)");
}

void timeSetEpoch(uint32_t epoch) {
  struct timeval tv = {(time_t)epoch, 0};
  settimeofday(&tv, nullptr);
  Serial.print("Clock set from page: ");
  Serial.println(epoch);
}
