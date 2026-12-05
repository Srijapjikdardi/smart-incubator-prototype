#pragma once
#include "Wire.h"
#include <deque>
#define I2C_SPEED_STANDARD 100000
#define I2C_SPEED_FAST 400000
#define MAX30105_ADDRESS 0x57
#define STORAGE_SIZE 4   // SparkFun library value on AVR: older samples are overwritten
namespace sim { extern bool maxPresent, finger; extern double ppgHr, ppgSpo2; extern long ppgDropped; }
class MAX30105 {
  unsigned long lastMs = 0; double phase = 0;
  std::deque<std::pair<uint32_t,uint32_t>> buf;   // (red, ir)
  void genOne() {
    phase += sim::ppgHr / 60.0 * 0.01;             // 100 samples/s
    double s = sin(2 * M_PI * phase);
    uint32_t red, ir;
    if (!sim::finger) { ir = 3000; red = 2500; }
    else { double R = (110.0 - sim::ppgSpo2) / 25.0; ir = (uint32_t)(100000 + 1000 * s); red = (uint32_t)(80000 + R * 800 * s); }
    buf.push_back({red, ir});
    if (buf.size() > STORAGE_SIZE) { buf.pop_front(); sim::ppgDropped++; }
  }
 public:
  bool begin(TwoWire& = Wire, uint32_t = I2C_SPEED_STANDARD, uint8_t = MAX30105_ADDRESS) { lastMs = sim::now_ms; return sim::maxPresent; }
  void setup(byte = 0x1F, byte = 4, byte = 3, int = 400, int = 411, int = 4096) {}
  uint16_t check() { int n = (sim::now_ms - lastMs) / 10; lastMs += n * 10; if (n > 32) { sim::ppgDropped += n - 32; for (int i = 0; i < n - 32; i++) phase += sim::ppgHr / 60.0 * 0.01; n = 32; } for (int i = 0; i < n; i++) genOne(); return n; }
  uint8_t available() { return !buf.empty(); }
  uint32_t getFIFORed() { return buf.empty() ? 0 : buf.front().first; }
  uint32_t getFIFOIR() { return buf.empty() ? 0 : buf.front().second; }
  void nextSample() { if (!buf.empty()) buf.pop_front(); }
};
