#pragma once
#include "Arduino.h"
namespace sim { extern bool hxPresent; extern double weightG; }
class HX711 {
  float scale_ = 1; long offset_ = 0; static const long ZERO = 8000;
  long raw() { return (long)(sim::weightG * scale_) + ZERO; }
 public:
  void begin(uint8_t, uint8_t, uint8_t = 128) {}
  bool is_ready() { return sim::hxPresent; }
  bool wait_ready_timeout(unsigned long t = 1000, unsigned long = 0) { if (!sim::hxPresent) sim::now_ms += t; return sim::hxPresent; }
  void set_scale(float s = 1.f) { scale_ = s; }
  void tare(uint8_t = 10) { if (!sim::hxPresent) { fprintf(stderr, "HANG: tare() with no HX711\n"); exit(3); } offset_ = ZERO; }
  float get_units(uint8_t = 1) { if (!sim::hxPresent) { fprintf(stderr, "HANG: read with no HX711\n"); exit(3); } return (raw() - offset_) / scale_; }
};
