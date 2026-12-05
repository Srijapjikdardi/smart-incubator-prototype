#pragma once
#include "Arduino.h"
#define DHT11 11
namespace sim { extern float dhtT, dhtH; extern bool dhtOk; }
class DHT {
 public:
  DHT(uint8_t, uint8_t) {}
  void begin() {}
  float readTemperature(bool = false, bool = false) { sim::now_ms += 25; return sim::dhtOk ? sim::dhtT : NAN; }
  float readHumidity(bool = false) { return sim::dhtOk ? sim::dhtH : NAN; }
};
