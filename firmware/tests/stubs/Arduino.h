// Minimal Arduino API for the off-device sim (tests/sim.cpp).
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#define PROGMEM
#define pgm_read_byte(a) (*(const uint8_t *)(a))
#define pgm_read_word(a) (*(const uint16_t *)(a))
#define constrain(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))

inline uint32_t g_millis = 1000; // the sim drives time explicitly
inline uint32_t millis() {
  return g_millis;
}
inline long random(long n) {
  return n > 0 ? rand() % n : 0;
}
inline long random(long a, long b) {
  return b > a ? a + rand() % (b - a) : a;
}

struct SerialStub {
  bool quiet = true;
  template <class T>
  void print(T) {}
  template <class T>
  void println(T) {}
  void println() {}
};
inline SerialStub Serial;

struct String {
  std::string s;
  String(const char *c = "") : s(c) {}
  size_t length() const { return s.size(); }
  char operator[](size_t i) const { return s[i]; }
  const char *c_str() const { return s.c_str(); }
};
