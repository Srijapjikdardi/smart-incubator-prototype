// Minimal Arduino core stub for host-side testing (not for upload)
#pragma once
#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <string>
using std::isnan;
typedef uint8_t byte;
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT 0
#define A0 14
#define A1 15
class __FlashStringHelper;
#define F(s) (reinterpret_cast<const __FlashStringHelper*>(s))

namespace sim {
  extern unsigned long now_ms;
  extern int pinState[32];
  int analogRead(uint8_t pin);
  void onDigitalWrite(uint8_t pin, int v);
}
inline unsigned long millis() { return sim::now_ms; }
inline void delay(unsigned long ms) { sim::now_ms += ms; }
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t p, int v) { sim::pinState[p] = v; sim::onDigitalWrite(p, v); }
inline int analogRead(uint8_t p) { return sim::analogRead(p); }
inline char* dtostrf(double v, signed char width, unsigned char prec, char* out) {
  sprintf(out, "%*.*f", width, prec, v); return out;   // like AVR: no bounds check
}

class Print {
 public:
  virtual void write(char c) = 0;
  virtual ~Print() {}
  void print(const char* s) { while (*s) write(*s++); }
  void print(const __FlashStringHelper* s) { print(reinterpret_cast<const char*>(s)); }
  void print(char c) { write(c); }
  void print(int v) { char b[16]; sprintf(b, "%d", v); print(b); }
  void print(unsigned int v) { char b[16]; sprintf(b, "%u", v); print(b); }
  void print(long v) { char b[24]; sprintf(b, "%ld", v); print(b); }
  void print(unsigned long v) { char b[24]; sprintf(b, "%lu", v); print(b); }
  void print(double v, int d = 2) { if (std::isnan(v)) { print("nan"); return; } char b[64]; sprintf(b, "%.*f", d, v); print(b); }
  template <typename T> void println(T v) { print(v); write('\n'); }
  void println(double v, int d) { print(v, d); write('\n'); }
};
class HardwareSerial : public Print {
 public:
  std::string out;
  void begin(unsigned long) {}
  void write(char c) override { out += c; }
};
extern HardwareSerial Serial;
