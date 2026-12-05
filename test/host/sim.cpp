// Host-side dry run of firmware/siimps/siimps.ino with simulated sensors.
// Build+run: ./run_tests.sh   (needs g++ only; does NOT test real hardware)
#include "Arduino.h"
#include "Wire.h"
#include <map>
#include <functional>
#include <vector>

namespace sim {
unsigned long now_ms = 0; int pinState[32] = {0};
float dhtT = 36.0, dhtH = 50; bool dhtOk = true;
float dsT = 36.8; bool dsOk = true; int dsRequests = 0;
bool hxPresent = true; double weightG = 2400;
bool maxPresent = true, finger = true; long ppgDropped = 0; double ppgHr = 130, ppgSpo2 = 97;
int airValue = 300; double pulseSensorBpm = 130;
int buzzerHighMs = 0, buzzerToggles = 0, lastBuzz = 0;
int analogRead(uint8_t pin) {
  if (pin == A1) return airValue;
  if (pin == A0) {                                    // Pulse Sensor: 512 baseline, peak once per beat
    double ph = fmod(now_ms / 60000.0 * pulseSensorBpm, 1.0);
    return (int)(512 + 200 * sin(2 * M_PI * ph));
  }
  return 0;
}
void onDigitalWrite(uint8_t p, int v) { if (p == 8 && v != lastBuzz) { buzzerToggles++; lastBuzz = v; } }
}
HardwareSerial Serial; TwoWire Wire;

#include "../../firmware/siimps/siimps.ino"

static int fails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("    FAIL: %s\n", msg); fails++; } } while (0)

// run loop for `sec` seconds; loop() iteration = 2 ms; optional event at a time
void run(double sec, std::function<void(unsigned long)> ev = nullptr) {
  unsigned long end = sim::now_ms + (unsigned long)(sec * 1000);
  while (sim::now_ms < end) {
    if (ev) ev(sim::now_ms);
    loop();
    if (lcd.overflow) { printf("    FAIL: LCD row overflow\n"); fails++; lcd.overflow = false; }
    sim::now_ms += 2;
  }
}
std::string row(int r) { return std::string(lcd.rows[r]); }
void lcdAt(unsigned long page) {  // keep running until the LCD has redrawn the given page (0 or 1)
  while (((sim::now_ms / 3000) % 3) == page) run(0.002);   // wait for the start of a fresh page
  while (((sim::now_ms / 3000) % 3) != page) run(0.002);
  run(1.1);
}
void show() { printf("    LCD [%s] [%s] alarms=0x%03X body=%.2f air=%.1f hum=%.0f hr=%d spo2=%d pulse=%d w=%.2f air=%d/%.0f\n",
  lcd.rows[0], lcd.rows[1], alarms, bodyTemp, airTemp, humidity, hrBpm, spo2, pulseBpm, weightKg, airRaw, airBaseline); }

int main(int argc, char** argv) {
  std::string s = argc > 1 ? argv[1] : "normal";
  std::map<std::string, std::function<void()>> pre = {
    {"body_high",  []{ sim::dsT = 38.0; }},
    {"body_low",   []{ sim::dsT = 36.0; }},
    {"airt_high",  []{ sim::dhtT = 38.0; }},
    {"airt_low",   []{ sim::dhtT = 34.0; }},
    {"hum_high",   []{ sim::dhtH = 70; }},
    {"hum_low",    []{ sim::dhtH = 30; }},
    {"hr_low",     []{ sim::ppgHr = 100; }},
    {"hr_high",    []{ sim::ppgHr = 180; }},
    {"spo2_low",   []{ sim::ppgSpo2 = 90; }},
    {"ds_fail",    []{ sim::dsOk = false; }},
    {"dht_fail",   []{ sim::dhtOk = false; }},
    {"no_finger",  []{ sim::finger = false; sim::ppgHr = 60; }},
    {"hx_missing", []{ sim::hxPresent = false; }},
    {"overweight", []{ sim::weightG = 9800; }},
    {"max_missing",[]{ sim::maxPresent = false; }},
    {"hx_garbage", []{ sim::weightG = 1e9; }},
    {"priority",   []{ sim::dsT = 38.0; sim::ppgSpo2 = 90; sim::dhtH = 70; }},
    {"pulse72",    []{ sim::pulseSensorBpm = 72; }},
    {"air_warmup", []{ sim::airValue = 900; }},
  };
  if (pre.count(s)) pre[s]();
  printf("[%s]\n", s.c_str());
  setup();
  CHECK(sim::now_ms < 3000 || s == "hx_missing", "setup blocks too long");

  if (s == "air_spike") {
    run(70, [](unsigned long t){ sim::airValue = t < 65000 ? 300 : 600; });
  } else if (s == "air_warmup") {
    run(35);
  } else {
    run(70);
  }
  lcdAt(0); show(); std::string p0r0 = row(0), p0r1 = row(1);
  lcdAt(1); show(); std::string p1r0 = row(0), p1r1 = row(1);
  lcdAt(2); show(); std::string p2r0 = row(0), p2r1 = row(1);
  int toggles0 = sim::buzzerToggles; run(3); bool buzzing = sim::buzzerToggles > toggles0;

  auto has = [](uint16_t b){ return (alarms & b) != 0; };
  if (s == "normal") {
    CHECK(alarms == 0, "no alarm expected");
    CHECK(!buzzing, "buzzer should be silent");
    CHECK(hrBpm >= 125 && hrBpm <= 135, "HR ~130");
    CHECK(spo2 >= 95 && spo2 <= 99, "SpO2 ~97");
    CHECK(pulseBpm >= 125 && pulseBpm <= 135, "Pulse ~130");
    CHECK(fabs(weightKg - 2.4) < 0.05, "weight ~2.40 kg");
    CHECK(airReady && fabs(airBaseline - 300) < 1, "air baseline 300");
    CHECK(sim::dsRequests > 20, "DS18B20 polled");
    CHECK(p0r0 == "Air:36.0C H:50% ", "page0 row0 text");
    CHECK(p0r1 == "Body:36.8C      ", "page0 row1 text");
    CHECK(p2r0 == "AirQ:OK         ", "page2 row0 text");
    CHECK(p2r1 == "Weight:2.40kg   ", "page2 row1 text");
    CHECK(p1r0.rfind("HR:1", 0) == 0 && p1r0.find("SpO2:9") != std::string::npos, "page1 row0 text");
    CHECK(Serial.out.find("ms,body_temp,air_temp") != std::string::npos, "CSV header");
  }
  if (s == "body_high")  { CHECK(alarms == A_BODY_HIGH, "only BODY TEMP HIGH"); CHECK(buzzing, "buzzer on"); CHECK(p0r1 == "!BODY TEMP HIGH ", "alarm row"); }
  if (s == "body_low")   { CHECK(alarms == A_BODY_LOW, "only BODY TEMP LOW (36.0 < 36.5)"); }
  if (s == "airt_high")  { CHECK(alarms == A_AIRT_HIGH, "only AIR TEMP HIGH"); CHECK(p0r1 == "!AIR TEMP HIGH  ", "alarm row"); }
  if (s == "airt_low")   { CHECK(alarms == A_AIRT_LOW, "only AIR TEMP LOW"); }
  if (s == "hum_high")   { CHECK(has(A_HUM_HIGH) && !has(A_HUM_LOW), "HUM HIGH"); }
  if (s == "hum_low")    { CHECK(has(A_HUM_LOW), "HUM LOW"); }
  if (s == "hr_low")     { CHECK(has(A_HR_LOW), "HR LOW"); CHECK(hrBpm >= 95 && hrBpm <= 105, "HR ~100"); }
  if (s == "hr_high")    { CHECK(has(A_HR_HIGH), "HR HIGH"); CHECK(hrBpm >= 172 && hrBpm <= 188, "HR ~180"); }
  if (s == "spo2_low")   { CHECK(has(A_SPO2_LOW), "SPO2 LOW"); CHECK(spo2 >= 88 && spo2 <= 92, "SpO2 ~90"); }
  if (s == "ds_fail")    { CHECK(alarms == A_FAULT, "probe missing -> SENSOR FAULT"); CHECK(p0r0 == "Air:36.0C H:50% ", "air still shown"); }
  if (s == "dht_fail")   { CHECK(alarms == A_FAULT, "DHT missing -> SENSOR FAULT"); CHECK(p0r0 == "Air:--C H:--%   ", "dashes shown"); CHECK(p0r1 == "!SENSOR FAULT   ", "fault row"); }
  if (s == "no_finger")  { CHECK(alarms == 0, "no HR alarm without finger"); CHECK(p1r0 == "HR:-- SpO2:--%  ", "HR dashes"); }
  if (s == "hx_missing") { CHECK(!scaleOk, "scale flagged missing"); CHECK(p2r1 == "Weight:--kg     ", "weight dashes"); CHECK(alarms == 0, "no alarm"); }
  if (s == "overweight") { CHECK(has(A_WEIGHT), "OVERWEIGHT"); }
  if (s == "max_missing"){ CHECK(!ppgOk, "MAX flagged missing"); CHECK(alarms == 0, "no alarm"); CHECK(p1r0 == "HR:-- SpO2:--%  ", "HR dashes"); }
  if (s == "hx_garbage") { CHECK(has(A_WEIGHT), "huge weight -> alarm"); CHECK(p1r1 == "!OVERWEIGHT     " && p0r0 == "Air:36.0C H:50% ", "rows ok"); }
  if (s == "priority")   { CHECK(has(A_BODY_HIGH) && has(A_SPO2_LOW) && has(A_HUM_HIGH), "all three set"); CHECK(p1r1 == "!BODY TEMP HIGH ", "highest priority shown"); }
  if (s == "pulse72")    { CHECK(pulseBpm >= 69 && pulseBpm <= 75, "Pulse ~72"); CHECK(hrBpm >= 125, "MAX HR independent"); }
  if (s == "air_warmup") { CHECK(!airReady && !has(A_AIR), "no air alarm in warm-up"); CHECK(p2r0 == "AirQ:WARM-UP    ", "WARM-UP shown"); }
  if (s == "air_spike")  { CHECK(has(A_AIR), "AIR POOR"); CHECK(fabs(airBaseline - 300) < 1, "baseline from warm-up"); }

  printf("    ppg samples dropped: %ld\n", sim::ppgDropped);
  CHECK(sim::ppgDropped <= 20, "PPG samples lost after start-up");
  printf(fails ? "  => FAILED (%d)\n" : "  => PASS\n", fails);
  return fails ? 1 : 0;
}
