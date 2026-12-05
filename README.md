# Smart Infant Incubator Parameter Monitoring System (SIIMPS)

A low-cost student prototype that monitors infant-incubator conditions with an Arduino UNO and raises a buzzer alert when a reading leaves its target range.

> **Status:** Second-year team prototype. The physical build is held by the college. The original 2024 Arduino code was not kept, so [`firmware/siimps/siimps.ino`](firmware/siimps/siimps.ino) is a **reference sketch rewritten in 2026** for the same hardware.
>
> **Not a medical device.** Not calibrated, not clinically tested, and never used with an infant.

![Sensor panel inside the cardboard enclosure, with labelled modules](images/hardware-sensor-panel.jpg)

## Project context

| | |
|---|---|
| Course | Second-year subject project, B.Tech Biomedical Engineering |
| Institute | Thapar Institute of Engineering & Technology (TIET), Department of Electrical & Instrumentation Engineering |
| Session | Jul–Dec 2024 |
| Team | 5 students |
| Supervisors | Dr. Deepti Mittal, Dr. Debasmita Mondal |

## What it does

- Reads temperature, humidity, air quality, weight, pulse, heart rate and SpO2 from off-the-shelf sensor modules.
- Shows the readings on a 16×2 I2C LCD.
- Sounds a buzzer when a reading is outside its target range.
- Monitors and alerts only. It does **not** heat, humidify or otherwise control the enclosure.

The prototype was run as a bench demonstration with a soft toy standing in for an infant.

## System overview

```
 Sensors                          Controller            Outputs
 ───────                          ──────────            ───────
 DHT11 (temp, humidity)    ─┐
 DS18B20 (temp)            ─┤
 MQ135 (air quality)       ─┤
 HX711 + 10 kg load cell   ─┼──►  Arduino UNO   ──┬──►  16×2 LCD (I2C)
 Pulse Sensor Amped        ─┤    (threshold      └──►  Buzzer
 MAX30102 (HR, SpO2)       ─┘     checks)
```

## Hardware

| Part | Purpose |
|---|---|
| Arduino UNO + breadboard | Controller and prototyping |
| DHT11 | Temperature and humidity |
| DS18B20 (waterproof probe) | Temperature |
| MQ135 | Air quality (CO2 / VOC indication) |
| HX711 + 10 kg load cell | Weight |
| Pulse Sensor Amped | Pulse |
| MAX30102 | Heart rate and SpO2 |
| 16×2 LCD with I2C backpack | Display |
| Buzzer | Alerts |
| Cardboard enclosure | Window cut-outs, sliding opening, side panel for the electronics |

## Design targets

Targets taken from the project poster. They are design goals, **not** measured performance.

| Parameter | Target range | Sensor |
|---|---|---|
| Temperature | 35–37.5 °C | DS18B20 |
| Humidity | 40–60 % RH | DHT11 |
| Air quality | Detect CO2 and VOCs | MQ135 |
| Heart rate | 120–160 bpm | MAX30102 |
| SpO2 | > 95 % | MAX30102 |

## Firmware

[`firmware/siimps/siimps.ino`](firmware/siimps/siimps.ino) is a simple, single-file sketch for the Arduino UNO.

| Check | Alarm when |
|---|---|
| Temperature (DS18B20; DHT11 as backup) | < 35.0 °C or > 37.5 °C |
| Humidity (DHT11) | < 40 % or > 60 % RH |
| Heart rate (MAX30102) | < 120 or > 160 bpm |
| SpO2 (MAX30102) | < 95 % |
| Air quality (MQ135) | > 1.5 × clean-air baseline taken in the first 60 s |
| Weight (HX711) | > 9.5 kg (close to the 10 kg load-cell limit) |
| Sensor fault | No temperature from either sensor, or no humidity |

- The LCD switches between two pages every 3 s (temperature, humidity, air, weight / heart rate, SpO2, pulse). Row 2 shows the most important active alarm.
- The buzzer beeps 300 ms on / 300 ms off while any alarm is active.
- A CSV line is printed on Serial at 115200 baud every second.
- Heart rate and SpO2 are only checked when a finger is on the MAX30102. The SpO2 value is a rough, uncalibrated ratio-of-ratios estimate.
- If the HX711 or MAX30102 is missing, the sketch keeps running and shows `--`.

**Wiring:** DHT11 → D2, DS18B20 → D3 (4.7 kΩ pull-up), HX711 DT/SCK → D4/D5, buzzer → D8, Pulse Sensor → A0, MQ135 → A1, LCD and MAX30102 → SDA A4 / SCL A5. The library list is at the top of the sketch.

**Before use:** set `HX711_COUNTS_PER_GRAM` with a known mass, keep the tray empty at power-on (tare), and power the MQ135 in clean air at start-up.

**Testing:** [`test/host/`](test/host) builds the sketch on a PC with simulated sensors and runs 19 scenarios (normal readings, each alarm, missing or failed sensors, alarm priority, warm-up). Run `test/host/run_tests.sh` (needs `g++`). These tests check the logic only.

**CI:** every push compiles the sketch for `arduino:avr:uno` with `arduino-cli` and runs the PC tests ([workflow](.github/workflows/ci.yml)). Last build: 20,770 bytes flash (64 %), 1,029 bytes RAM (50 %). The rewritten sketch has not been run on the physical prototype.

## Bench readings

One reading per sensor, taken at room conditions to confirm wiring and communication. These are **not** calibration or validation results.

| Sensor | Reading | Note |
|---|---|---|
| DHT11 | 26.2 °C, 82 % RH | Room air, outside the design range |
| DS18B20 | 22.94 °C | Differs from DHT11 by ~3.3 °C; no cross-calibration was done |
| MQ135 | 711.32 | Uncalibrated value |
| HX711 | 306.55 | Uncalibrated value |
| MAX30102 | 120.68 bpm, SpO2 96 % | Single reading, not validated against a reference oximeter |

## My contribution

- Integrated most of the sensors and wrote the Arduino code that read them.
- Shared soldering, sensor placement and enclosure construction with the team.

The team also spoke informally with parents and doctors, and made a rough cost estimate (under ₹1 lakh if ever commercialised; an estimate only).

## What I learned

- Wiring and reading I2C, 1-Wire, analog and load-cell (HX711) sensors on one microcontroller.
- Why raw sensor output is not a measurement: the MQ135 and HX711 values mean nothing without calibration, and two temperature sensors in the same box disagreed by several degrees.
- How far a breadboard prototype is from a medical device: regulated incubators need closed-loop thermal control, alarms and safety testing.

## Limitations

- Breadboard wiring and a cardboard enclosure.
- No calibration against reference instruments.
- Some readings (for example, the Pulse Sensor Amped value) were not valid heart-rate measurements.
- No heater, fan or feedback control. No data logging or remote monitoring.
- The original 2024 firmware was not kept; the sketch in this repository is a rewrite.
- Standards looked at during design: ISO 13485 (quality management) and IEEE 2700-2017 (sensor performance parameters). The prototype was not built or tested to either. The safety standard that applies to real infant incubators is IEC 60601-2-19.

## Possible next steps

- Calibrate each sensor against a reference instrument and record the error.
- Add closed-loop temperature control (heater and fan with PID).
- Log readings to SD card or over Wi-Fi (for example, an ESP32) for trend review.
- Replace the breadboard with a soldered PCB and an enclosure that can be cleaned.

## Repository contents

```
firmware/siimps/siimps.ino      # reference Arduino UNO sketch (2026 rewrite)
test/host/                      # PC simulation: stub libraries + 19 test scenarios
images/
├── hardware-sensor-panel.jpg   # labelled sensor panel and LCD
└── hardware-top-view.jpg       # top view of the enclosure during the bench demo
```

![Top view of the enclosure during the bench demonstration](images/hardware-top-view.jpg)
