// Dev tool (not part of the sim): searches seeds / presets for the built-in
// scripts' game steps and prints how each candidate plays out.
//   g++ -std=c++17 -O2 -Itests/stubs -Itests -isystem <ArduinoJson/src> -o /tmp/tune tests/show_tune.cpp
//   /tmp/tune snake|breakout|tetris | full <breakout|tetris> N | frames <mode> <ms> [seed] | frames '<step json>' <stride> | play <script.json>
// Unity build: the .inc files below use these headers, so clangd must keep them.
// IWYU pragma: begin_keep
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "Arduino.h"
#include "Adafruit_NeoPixel.h"
#include "sim_sources.inc"
// IWYU pragma: end_keep
#include "show_fakes.inc"
#include "show_harness.inc"

static sh::Take probe(const std::string &step, std::function<void(uint8_t, uint32_t)> f = nullptr) {
  std::string js = "{\"seed\":1,\"steps\":[" + step + "]}";
  char err[120];
  if (!show::saveScript(0, js.c_str(), js.size(), err, sizeof(err))) {
    printf("script rejected: %s\n  %s\n", err, js.c_str());
    exit(1);
  }
  return sh::play(0, 0, f);
}

int main(int argc, char **argv) {
  const std::string what = argc > 1 ? argv[1] : "snake";
  const int maxSeed = (argc > 2 && what != "frames") ? atoi(argv[2]) : 40;
  if (what == "snake") {
    for (int preset : {8, 10, 12, 14}) {
      for (int turbo : {5}) {
        for (int seed = 1; seed <= maxSeed; seed++) {
          std::vector<int> len;
          char b[200];
          snprintf(b, sizeof b,
                   "{\"m\":\"snake\",\"ms\":4000,\"preset\":%d,\"turbo\":%d,\"seed\":%d}", preset,
                   turbo, seed);
          probe(b, [&](uint8_t, uint32_t) { len.push_back(snake::length()); });
          int ate = len.back() - preset;
          int f1 = -1;
          for (size_t i = 0; i < len.size(); i++)
            if (len[i] > preset) {
              f1 = i;
              break;
            }
          printf("snake preset %2d turbo %d seed %3d: ate %2d in %zu frames, first apple at frame "
                 "%d, final len %d\n",
                 preset, turbo, seed, ate, len.size(), f1, len.back());
        }
      }
    }
  } else if (what == "play") {
    // play <script.json>: real timeline of a script
    FILE *f = fopen(argv[2], "rb");
    std::string js;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) js.append(buf, n);
    fclose(f);
    char err[160];
    if (!show::saveScript(0, js.c_str(), js.size(), err, sizeof err)) {
      printf("rejected: %s\n", err);
      return 1;
    }
    auto t = sh::play(0, 0);
    printf("%-3s %8s %8s  %-3s %s\n", "#", "start", "dur", "ev", "mode");
    for (size_t i = 0; i < t.steps.size(); i++)
      printf("%-3zu %8.3f %8.3f  %-3d %s\n", i + 1, t.steps[i].startMs / 1000.0,
             t.steps[i].durMs / 1000.0, t.steps[i].byEvent, "");
    printf("total %.3f s, %u frames, stored %zu bytes\n", t.totalMs / 1000.0, t.frames, js.size());
  } else if (what == "full") {
    // full <breakout|tetris> <maxSeed>: whole games at normal speed
    const std::string mode = argv[2];
    const int top = atoi(argv[3]);
    for (int seed = 1; seed <= top; seed++) {
      char b[260];
      snprintf(b, sizeof b,
               "{\"m\":\"%s\",\"ms\":65000,\"until\":\"%s\",\"hold\":1000,\"seed\":%d}",
               mode.c_str(), mode == "breakout" ? "cleared" : "gameover", seed);
      bool won = false;
      const uint32_t l0 = tetris::linesCleared();
      int endAt = -1;
      auto t = probe(b, [&](uint8_t, uint32_t n) {
        if (mode == "breakout" && breakout::won() && endAt < 0) {
          won = true;
          endAt = n;
        }
        if (mode == "tetris" && tetris::toppedOut() && endAt < 0) endAt = n;
      });
      printf("%s seed %3d: step %.1fs byEvent=%d won=%d lines=%u eventAt=%.1fs\n", mode.c_str(),
             seed, t.steps[0].durMs / 1000.0, t.steps[0].byEvent, won, tetris::linesCleared() - l0,
             endAt * 0.033);
    }
  } else if (what == "frames") {
    // frames <mode> <ms> [seed]: dump every 6th frame as 8x8 rgb hex rows to stdout (for a contact sheet)
    // frames <mode> <ms> [seed]   or   frames '<step json>' <stride>
    const std::string mode = argv[2];
    std::string stepJson;
    int stride = 6;
    if (mode[0] == '{') {
      stepJson = mode;
      stride = atoi(argv[3]);
    } else {
      char b[240];
      snprintf(b, sizeof b, "{\"m\":\"%s\",\"ms\":%d,\"seed\":%d}", mode.c_str(), atoi(argv[3]),
               argc > 4 ? atoi(argv[4]) : 1);
      stepJson = b;
    }
    probe(stepJson, [&](uint8_t, uint32_t n) {
      if (n % stride == 0) {
        printf("F");
        for (int i = 0; i < 192; i++) printf("%02x", intendedRgb[i]);
        printf("\n");
      }
    });
  } else if (what == "breakout") {
    for (int preset : {5, 6, 7, 8}) {
      for (int turbo : {3, 4}) {
        for (int seed = 1; seed <= maxSeed; seed++) {
          char b[240];
          snprintf(b, sizeof b,
                   "{\"m\":\"breakout\",\"ms\":14000,\"preset\":%d,\"turbo\":%d,\"until\":"
                   "\"cleared\",\"hold\":1200,\"seed\":%d}",
                   preset, turbo, seed);
          bool won = false;
          int minLeft = 99, wonAt = -1;
          auto t = probe(b, [&](uint8_t, uint32_t n) {
            if (breakout::won() && wonAt < 0) {
              won = true;
              wonAt = n;
            }
            if (!won) minLeft = std::min<int>(minLeft, breakout::bricksLeft());
          });
          printf("breakout preset %d turbo %d seed %3d: won=%d at frame %d (%.1fs) step %.1fs "
                 "byEvent=%d\n",
                 preset, turbo, seed, won, wonAt, wonAt * 0.033, t.steps[0].durMs / 1000.0,
                 t.steps[0].byEvent);
        }
      }
    }
  } else if (what == "tetris") {
    for (int preset : {4, 5, 6}) {
      for (int turbo : {3}) {
        for (int seed = 1; seed <= maxSeed; seed++) {
          char b[240];
          snprintf(b, sizeof b,
                   "{\"m\":\"tetris\",\"ms\":14000,\"preset\":%d,\"turbo\":%d,\"until\":"
                   "\"gameover\",\"hold\":1200,\"seed\":%d}",
                   preset, turbo, seed);
          const uint32_t l0 = tetris::linesCleared();
          int overAt = -1;
          auto t = probe(b, [&](uint8_t, uint32_t n) {
            if (tetris::toppedOut() && overAt < 0) overAt = n;
          });
          printf("tetris preset %d turbo %d seed %3d: lines %u, topped out at frame %d (%.1fs), "
                 "step %.1fs byEvent=%d\n",
                 preset, turbo, seed, tetris::linesCleared() - l0, overAt, overAt * 0.033,
                 t.steps[0].durMs / 1000.0, t.steps[0].byEvent);
        }
      }
    }
  }
  return 0;
}
