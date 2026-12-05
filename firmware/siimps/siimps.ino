/*
  SIIMPS - Smart Infant Incubator Parameter Monitoring System
  Board: Arduino UNO

  Reference sketch written in 2026 to document the 2024 student prototype.
  It is NOT the original project code. Prototype only. NOT a medical device.

  What it does: reads every sensor, shows values on a 16x2 I2C LCD,
  prints a CSV line on Serial (115200 baud) and sounds the buzzer when a
  reading is outside its threshold. It does not control heating or humidity.

  Libraries (install from Arduino IDE > Library Manager):
    - LiquidCrystal I2C        (Frank de Brabander)
    - DHT sensor library       (Adafruit) + Adafruit Unified Sensor
    - OneWire                  (Paul Stoffregen)
    - DallasTemperature        (Miles Burton)
    - HX711 Arduino Library    (Bogdan Necula), version 0.7.3 or newer
    - SparkFun MAX3010x Pulse and Proximity Sensor Library

  Wiring:
    DHT11 data          -> D2
    DS18B20 probe       -> D3   (4.7 kOhm pull-up from D3 to 5V); probe on the infant
    DHT11               -> measures incubator air temperature and humidity
    HX711 DT / SCK      -> D4 / D5
    Buzzer (+)          -> D8   (active buzzer; a passive one needs tone())
    Pulse Sensor signal -> A0
    MQ135 analog out    -> A1
    LCD + MAX30102      -> SDA A4, SCL A5 (shared I2C bus)
                           LCD address 0x27 (some modules use 0x3F)
                           MAX30102 address 0x57
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <HX711.h>
#include "MAX30105.h"   // SparkFun library, also drives the MAX30102
#include "heartRate.h"  // SparkFun beat detector

// ---------------- Pins ----------------
const uint8_t PIN_DHT       = 2;
const uint8_t PIN_DS18B20   = 3;
const uint8_t PIN_HX711_DT  = 4;
const uint8_t PIN_HX711_SCK = 5;
const uint8_t PIN_BUZZER    = 8;
const uint8_t PIN_PULSE     = A0;
const uint8_t PIN_MQ135     = A1;

// ---------------- Alarm thresholds (project poster, Table 2) ----------------
const float AIR_TEMP_LOW_C   = 35.0;  // incubator air, DHT11
const float AIR_TEMP_HIGH_C  = 37.5;
const float BODY_TEMP_LOW_C  = 36.5;  // infant core/skin probe, DS18B20
const float BODY_TEMP_HIGH_C = 37.5;
const float HUM_LOW_PCT    = 40.0;
const float HUM_HIGH_PCT   = 60.0;
const int   HR_LOW_BPM     = 120;
const int   HR_HIGH_BPM    = 160;
const int   SPO2_LOW_PCT   = 95;
const float AIR_HIGH_RATIO = 1.5;   // alarm if MQ135 reading > 1.5 x clean-air baseline
const float WEIGHT_MAX_KG  = 9.5;   // 10 kg load cell: alarm close to its limit

// ---------------- Calibration (set these for your own hardware) ----------------
const float HX711_COUNTS_PER_GRAM = 420.0;  // placeholder: calibrate with a known mass
const unsigned long AIR_WARMUP_MS = 60000;  // MQ135 clean-air baseline is averaged over this time
const uint32_t FINGER_IR_MIN      = 50000;  // MAX30102 IR level below this = no finger / no skin
const int  PULSE_THRESHOLD        = 550;    // Pulse Sensor beat threshold (ADC counts)
const int  PULSE_RELEASE          = 500;    // signal must fall below this before next beat
const unsigned long PPG_SAMPLE_MS = 10;     // MAX30102: 400 Hz with 4-sample averaging = 100 Hz
const uint16_t SPO2_WINDOW        = 200;    // samples per SpO2 estimate (2 s)
const unsigned long BEAT_TIMEOUT_MS = 3000; // heart rate shown as "--" if no beat for 3 s

// ---------------- Alarms (listed in display priority order) ----------------
const uint8_t ALARM_COUNT = 12;
const char* const ALARM_TEXT[ALARM_COUNT] = {
  "SENSOR FAULT", "BODY TEMP HIGH", "BODY TEMP LOW", "SPO2 LOW", "HR HIGH", "HR LOW",
  "AIR TEMP HIGH", "AIR TEMP LOW", "HUM HIGH", "HUM LOW", "AIR POOR", "OVERWEIGHT"
};
enum : uint16_t {
  A_FAULT = 1 << 0, A_BODY_HIGH = 1 << 1, A_BODY_LOW = 1 << 2, A_SPO2_LOW = 1 << 3,
  A_HR_HIGH = 1 << 4, A_HR_LOW = 1 << 5, A_AIRT_HIGH = 1 << 6, A_AIRT_LOW = 1 << 7,
  A_HUM_HIGH = 1 << 8, A_HUM_LOW = 1 << 9, A_AIR = 1 << 10, A_WEIGHT = 1 << 11
};

// ---------------- Devices ----------------
LiquidCrystal_I2C lcd(0x27, 16, 2);
DHT dht(PIN_DHT, DHT11);
OneWire oneWire(PIN_DS18B20);
DallasTemperature ds18b20(&oneWire);
HX711 scale;
MAX30105 ppg;

// ---------------- Readings ----------------
float bodyTemp = NAN;   // DS18B20 probe on the infant (core/skin temperature)
float airTemp  = NAN;   // DHT11, incubator air temperature
float humidity = NAN;
int   airRaw = 0;
float airBaseline = 0;
bool  airReady = false;
unsigned long airSum = 0;
unsigned int  airCount = 0;
float weightKg = NAN;
bool  scaleOk = false;

bool  ppgOk = false;
bool  fingerOn = false;
int   hrBpm = 0;
unsigned long lastHrBeatMs = 0;
unsigned long ppgSampleCount = 0;
unsigned long lastHrBeatSample = 0;
uint8_t hrHist[4];
uint8_t hrIdx = 0, hrFilled = 0;
int   spo2 = 0;
uint16_t spo2N = 0;
uint32_t redMin, redMax, irMin, irMax, redSum, irSum;

int   pulseBpm = 0;
unsigned long lastPulseBeatMs = 0;
bool  pulseHigh = false;

uint16_t alarms = 0;
bool dsWaiting = false;
unsigned long tDht = 0, tDs = 0, tAir = 0, tScale = 0, tEval = 0, tLcd = 0;

void readPpg(unsigned long now);   // defined below; called often so the sensor FIFO never overflows

// ---------------- Helpers ----------------
bool hrValid(unsigned long now)   { return fingerOn && hrBpm > 0 && now - lastHrBeatMs < BEAT_TIMEOUT_MS; }
bool spo2Valid()                  { return fingerOn && spo2 > 0; }
bool pulseValid(unsigned long now){ return pulseBpm > 0 && now - lastPulseBeatMs < BEAT_TIMEOUT_MS; }

// Format a float into out (at least 10 bytes): "--" when missing, "ERR" when out of range
void fmt(char* out, float v, uint8_t decimals) {
  if (isnan(v)) { strcpy(out, "--"); return; }
  if (v > 999.0 || v < -99.0) { strcpy(out, "ERR"); return; }  // e.g. uncalibrated HX711
  dtostrf(v, 1, decimals, out);
}

void printRow(uint8_t row, const char* text) {
  char line[17];
  snprintf(line, sizeof(line), "%-16s", text);   // pad to 16 so old characters are cleared
  lcd.setCursor(0, row);
  lcd.print(line);
  readPpg(millis());   // LCD writes are slow (~1 ms per character)
}

void resetSpo2Window() {
  spo2N = 0;
  redSum = irSum = 0;
  redMin = irMin = 0xFFFFFFFFUL;
  redMax = irMax = 0;
}

// ---------------- Sensor reading ----------------
void readDht() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  humidity = h;   // NaN if the read failed
  airTemp  = t;
}

void readDs18b20() {
  float t = ds18b20.getTempCByIndex(0);
  bodyTemp = (t == DEVICE_DISCONNECTED_C || t < -50.0) ? NAN : t;
}

void readAir(unsigned long now) {
  airRaw = analogRead(PIN_MQ135);
  if (!airReady) {
    airSum += airRaw;
    airCount++;
    if (now >= AIR_WARMUP_MS && airCount > 0) {
      airBaseline = (float)airSum / airCount;
      airReady = true;
    }
  }
}

void readPulseSensor(unsigned long now) {
  int s = analogRead(PIN_PULSE);
  if (!pulseHigh && s > PULSE_THRESHOLD) {
    pulseHigh = true;
    unsigned long ibi = now - lastPulseBeatMs;   // time between beats
    lastPulseBeatMs = now;
    if (ibi >= 250 && ibi <= 1500) {            // 40-240 bpm
      int bpm = 60000UL / ibi;
      pulseBpm = (pulseBpm == 0) ? bpm : (pulseBpm * 3 + bpm) / 4;
    }
  } else if (pulseHigh && s < PULSE_RELEASE) {
    pulseHigh = false;
  }
}

void processPpgSample(uint32_t ir, uint32_t red, unsigned long now) {
  ppgSampleCount++;
  if (ir < FINGER_IR_MIN) {           // no finger or skin on the sensor
    fingerOn = false;
    hrBpm = 0; spo2 = 0; hrFilled = 0;
    resetSpo2Window();
    return;
  }
  fingerOn = true;

  // Heart rate: time between beats, measured in samples (robust to FIFO batching)
  if (checkForBeat((long)ir)) {
    unsigned long ms = (ppgSampleCount - lastHrBeatSample) * PPG_SAMPLE_MS;
    lastHrBeatSample = ppgSampleCount;
    lastHrBeatMs = now;
    if (ms >= 250 && ms <= 1500) {
      hrHist[hrIdx] = 60000UL / ms;
      hrIdx = (hrIdx + 1) % 4;
      if (hrFilled < 4) hrFilled++;
      int sum = 0;
      for (uint8_t i = 0; i < hrFilled; i++) sum += hrHist[i];
      hrBpm = sum / hrFilled;
    }
  }

  // SpO2: simple ratio-of-ratios estimate over a 2 s window (uncalibrated)
  if (red < redMin) redMin = red;
  if (red > redMax) redMax = red;
  if (ir < irMin) irMin = ir;
  if (ir > irMax) irMax = ir;
  redSum += red;
  irSum  += ir;
  if (++spo2N >= SPO2_WINDOW) {
    float acRed = redMax - redMin, acIr = irMax - irMin;
    float dcRed = (float)redSum / spo2N, dcIr = (float)irSum / spo2N;
    if (acIr > 0 && dcRed > 0) {
      float r = (acRed / dcRed) / (acIr / dcIr);
      float s = 110.0 - 25.0 * r;               // common empirical approximation
      if (s >= 70.0 && s <= 100.0) {
        spo2 = (spo2 == 0) ? (int)(s + 0.5) : (spo2 * 3 + (int)(s + 0.5)) / 4;
      }
    }
    resetSpo2Window();
  }
}

void readPpg(unsigned long now) {
  if (!ppgOk) return;
  ppg.check();                        // move new samples from the sensor FIFO
  while (ppg.available()) {
    uint32_t red = ppg.getFIFORed();
    uint32_t ir  = ppg.getFIFOIR();
    ppg.nextSample();
    processPpgSample(ir, red, now);
  }
}

// ---------------- Alarms, buzzer, display ----------------
uint16_t evaluateAlarms(unsigned long now) {
  uint16_t a = 0;
  if (isnan(bodyTemp) || isnan(airTemp) || isnan(humidity)) a |= A_FAULT;
  if (!isnan(bodyTemp)) {
    if (bodyTemp > BODY_TEMP_HIGH_C) a |= A_BODY_HIGH;
    else if (bodyTemp < BODY_TEMP_LOW_C) a |= A_BODY_LOW;
  }
  if (!isnan(airTemp)) {
    if (airTemp > AIR_TEMP_HIGH_C) a |= A_AIRT_HIGH;
    else if (airTemp < AIR_TEMP_LOW_C) a |= A_AIRT_LOW;
  }
  if (!isnan(humidity)) {
    if (humidity > HUM_HIGH_PCT) a |= A_HUM_HIGH;
    else if (humidity < HUM_LOW_PCT) a |= A_HUM_LOW;
  }
  if (airReady && airRaw > airBaseline * AIR_HIGH_RATIO) a |= A_AIR;
  if (hrValid(now)) {
    if (hrBpm > HR_HIGH_BPM) a |= A_HR_HIGH;
    else if (hrBpm < HR_LOW_BPM) a |= A_HR_LOW;
  }
  if (spo2Valid() && spo2 < SPO2_LOW_PCT) a |= A_SPO2_LOW;
  if (!isnan(weightKg) && weightKg > WEIGHT_MAX_KG) a |= A_WEIGHT;
  return a;
}

void updateBuzzer(unsigned long now) {
  bool on = alarms && ((now / 300) % 2 == 0);    // 300 ms on / 300 ms off
  digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
}

void updateLcd(unsigned long now) {
  char a[10], b[10], line[17];
  uint8_t page = (now / 3000) % 3;               // 3 pages, 3 s each

  if (page == 0) {
    fmt(a, airTemp, 1);
    fmt(b, humidity, 0);
    snprintf(line, sizeof(line), "Air:%sC H:%s%%", a, b);
    printRow(0, line);
    fmt(a, bodyTemp, 1);
    snprintf(line, sizeof(line), "Body:%sC", a);
  } else if (page == 2) {
    const char* air = !airReady ? "WARM-UP" : (airRaw > airBaseline * AIR_HIGH_RATIO ? "POOR" : "OK");
    snprintf(line, sizeof(line), "AirQ:%s", air);
    printRow(0, line);
    if (scaleOk) fmt(b, weightKg, 2); else strcpy(b, "--");
    snprintf(line, sizeof(line), "Weight:%skg", b);
  } else {
    if (hrValid(now)) snprintf(a, sizeof(a), "%d", hrBpm); else strcpy(a, "--");
    if (spo2Valid())  snprintf(b, sizeof(b), "%d", spo2);  else strcpy(b, "--");
    snprintf(line, sizeof(line), "HR:%s SpO2:%s%%", a, b);
    printRow(0, line);
    if (pulseValid(now)) snprintf(a, sizeof(a), "%d", pulseBpm); else strcpy(a, "--");
    snprintf(line, sizeof(line), "Pulse:%s bpm", a);
  }

  if (alarms) {                                  // row 2 shows the top alarm instead
    for (uint8_t i = 0; i < ALARM_COUNT; i++) {
      if (alarms & (1 << i)) { snprintf(line, sizeof(line), "!%s", ALARM_TEXT[i]); break; }
    }
  }
  printRow(1, line);
}

void printSerial(unsigned long now) {
  // ms,body_temp,air_temp,humidity,air_raw,weight_kg,hr,spo2,pulse,alarms
  Serial.print(now);                 Serial.print(',');
  Serial.print(bodyTemp, 2);         Serial.print(',');
  Serial.print(airTemp, 1);          Serial.print(',');
  Serial.print(humidity, 0);         Serial.print(',');
  Serial.print(airRaw);              Serial.print(',');
  Serial.print(weightKg, 2);         Serial.print(',');
  Serial.print(hrValid(now) ? hrBpm : 0);       Serial.print(',');
  Serial.print(spo2Valid() ? spo2 : 0);         Serial.print(',');
  Serial.print(pulseValid(now) ? pulseBpm : 0); Serial.print(',');
  Serial.println(alarms);
}

// ---------------- Setup and loop ----------------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT);

  lcd.init();
  lcd.backlight();
  printRow(0, "SIIMPS");
  printRow(1, "Starting...");

  dht.begin();
  ds18b20.begin();
  ds18b20.setWaitForConversion(false);   // do not block 750 ms per reading

  scale.begin(PIN_HX711_DT, PIN_HX711_SCK);
  if (scale.wait_ready_timeout(1000)) {
    scale.set_scale(HX711_COUNTS_PER_GRAM);
    scale.tare(10);                      // tray must be empty at power-on
    scaleOk = true;
  } else {
    Serial.println(F("HX711 not found"));
  }

  if (ppg.begin(Wire, I2C_SPEED_STANDARD)) {
    ppg.setup(0x1F, 4, 2, 400, 411, 4096); // LED power, avg 4, red+IR, 400 Hz, 411 us, 4096 nA
    ppgOk = true;
  } else {
    Serial.println(F("MAX30102 not found"));
  }
  resetSpo2Window();

  digitalWrite(PIN_BUZZER, HIGH);        // short start-up beep = buzzer works
  delay(200);
  digitalWrite(PIN_BUZZER, LOW);

  Serial.println(F("ms,body_temp,air_temp,humidity,air_raw,weight_kg,hr,spo2,pulse,alarms"));
}

void loop() {
  unsigned long now = millis();

  readPulseSensor(now);
  readPpg(now);

  // Slow reads are followed by readPpg(): the SparkFun library keeps only 4 samples (40 ms) on an UNO
  if (now - tDht >= 2000) { tDht = now; readDht(); readPpg(millis()); }
  if (!dsWaiting && now - tDs >= 2000) { ds18b20.requestTemperatures(); dsWaiting = true; tDs = now; }
  if (dsWaiting && now - tDs >= 800)   { readDs18b20(); dsWaiting = false; readPpg(millis()); }
  if (now - tAir >= 1000) { tAir = now; readAir(now); }
  if (scaleOk && now - tScale >= 500 && scale.is_ready()) {
    tScale = now;
    weightKg = scale.get_units(1) / 1000.0;   // grams -> kg
  }
  if (now - tEval >= 500) { tEval = now; alarms = evaluateAlarms(now); }

  updateBuzzer(now);
  if (now - tLcd >= 1000) { tLcd = now; updateLcd(now); printSerial(now); }
}
