#pragma once
#include "OneWire.h"
#define DEVICE_DISCONNECTED_C -127
namespace sim { extern float dsT; extern bool dsOk; extern int dsRequests; }
class DallasTemperature {
 public:
  DallasTemperature(OneWire*) {}
  void begin() {}
  void setWaitForConversion(bool) {}
  void requestTemperatures() { sim::dsRequests++; }
  float getTempCByIndex(uint8_t) { sim::now_ms += 15; return sim::dsOk ? sim::dsT : DEVICE_DISCONNECTED_C; }
};
