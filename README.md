# Smart Infant Incubator Parameter Monitoring System (SIIMPS)

A low-cost student prototype that monitors infant-incubator conditions and infant vital signs with an Arduino UNO, and raises a buzzer alert when a reading leaves its target range.

> **Status:** Second-year (3rd semester) team prototype. The physical build is held by the college. The original 2024 Arduino code was not kept, so [`firmware/siimps/siimps.ino`](firmware/siimps/siimps.ino) is a **reference sketch rewritten in 2026** for the same hardware.
>
> **Not a medical device.** Not calibrated, not clinically tested, and never used with an infant.

![Sensor panel inside the cardboard enclosure, with labelled modules](images/hardware-sensor-panel.jpg)

## Project context

| | |
|---|---|
| Course | BMC: hands-on sensor project in the 2nd year (3rd semester) of B.Tech Biomedical Engineering, done before the final-year capstone. The course called it a "Freshman Project", which is the label on the poster |
| Institute | Thapar Institute of Engineering & Technology (TIET), Department of Electrical & Instrumentation Engineering |
| Session | Jul–Dec 2024 |
| Team | Reeti Mrinali Bordoloi, Lavanya Kharbanda, Mannat Mangla, Sri Japji Kaur Dardi, Jasmine |
| Supervisors | Dr. Deepti Mittal (Associate Professor, DEIE), Dr. Debasmita Mondal (Assistant Professor, DEIE) |

**Aim (from the project poster):** an affordable, user-friendly and portable incubator monitor that measures vital parameters, shows them on an LCD, and alerts staff with a buzzer so they can act quickly, with a design simple enough for staff with minimal training in low-resource settings.

## What it does

- Measures incubator air temperature and humidity, air quality, infant body temperature, weight, pulse, heart rate and SpO2 with off-the-shelf sensor modules.
- Shows the readings on a 16×2 I2C LCD.
- Sounds a buzzer when a reading is outside its target range.
- Monitors and alerts only. It does **not** heat, humidify or otherwise control the enclosure.

The prototype was run as a bench demonstration with a soft toy standing in for an infant.

## System overview

```
 Sensors                               Controller            Outputs
 ───────                               ──────────            ───────
 DHT11 (air temp, humidity)      ─┐
 DS18B20 probe (body temp)       ─┤
 MQ135 (air quality)             ─┤
 HX711 + 10 kg load cell (weight)─┼──►  Arduino UNO   ──┬──►  16×2 LCD (I2C)
 Pulse Sensor Amped (pulse)      ─┤    (threshold      └──►  Buzzer
 MAX30102 (heart rate, SpO2)     ─┘     checks)
```

## Hardware

| Part | Purpose |
|---|---|
| Arduino UNO + breadboard | Controller and prototyping |
| DHT11 | Incubator air temperature and humidity |
| DS18B20 (waterproof probe) | Infant body (core/skin) temperature |
| MQ135 | Air quality (CO2 / VOC indication) |
| HX711 + 10 kg load cell | Weight |
| Pulse Sensor Amped | Pulse |
| MAX30102 | Heart rate and SpO2 |
| 16×2 LCD with I2C backpack | Display |
| Buzzer | Alerts |
| Cardboard enclosure | Window cut-outs, sliding opening, side panel for the electronics |

## Design parameters

From Table 2 of the project poster. These are design goals, **not** measured performance.

| Parameter | Target | Sensor |
|---|---|---|
| Incubator air temperature | 35–37.5 °C (±0.5 °C) | DHT11* |
| Humidity | 40–60 % RH | DHT11 |
| Air quality | Detect CO2 and VOCs | MQ135 |
| Core body temperature | 36.5–37.5 °C (±0.1 °C) | DS18B20 |
| Heart rate | 120–160 bpm | MAX30102 |
| SpO2 | > 95 % | MAX30102 |
| Alarms | Audible alarm for abnormal readings or sensor errors | Buzzer |
| Display | Temperature, humidity and vitals on screen | LCD with I2C |

\*The poster lists DS18B20 for both temperature rows. The firmware uses the DHT11 for air temperature so that the DS18B20 probe can stay on the infant.

## Firmware

[`firmware/siimps/siimps.ino`](firmware/siimps/siimps.ino) is a simple, single-file sketch for the Arduino UNO.

| Check | Alarm when |
|---|---|
| Body temperature (DS18B20) | < 36.5 °C or > 37.5 °C |
| Air temperature (DHT11) | < 35.0 °C or > 37.5 °C |
| Humidity (DHT11) | < 40 % or > 60 % RH |
| Heart rate (MAX30102) | < 120 or > 160 bpm |
| SpO2 (MAX30102) | < 95 % |
| Air quality (MQ135) | > 1.5 × clean-air baseline taken in the first 60 s |
| Weight (HX711) | > 9.5 kg (close to the 10 kg load-cell limit) |
| Sensor fault | DS18B20 or DHT11 not responding |

- The LCD cycles through three pages, 3 s each: air temperature, humidity and body temperature; heart rate, SpO2 and pulse; air quality and weight. Row 2 shows the most important active alarm.
- The buzzer beeps 300 ms on / 300 ms off while any alarm is active.
- A CSV line is printed on Serial at 115200 baud every second.
- Heart rate and SpO2 are only checked when a finger or skin is on the MAX30102. The SpO2 value is a rough, uncalibrated ratio-of-ratios estimate.
- If the HX711 or MAX30102 is missing, the sketch keeps running and shows `--`.

**Wiring:** DHT11 → D2, DS18B20 → D3 (4.7 kΩ pull-up), HX711 DT/SCK → D4/D5, buzzer → D8, Pulse Sensor → A0, MQ135 → A1, LCD and MAX30102 → SDA A4 / SCL A5. The library list is at the top of the sketch.

**Before use:** set `HX711_COUNTS_PER_GRAM` with a known mass, keep the tray empty at power-on (tare), and power the MQ135 in clean air at start-up.

**Testing:** [`test/host/`](test/host) builds the sketch on a PC with simulated sensors and runs 21 scenarios (normal readings, each alarm, missing or failed sensors, alarm priority, warm-up). Run `test/host/run_tests.sh` (needs `g++`). These tests check the logic only.

**CI:** every push compiles the sketch for `arduino:avr:uno` with `arduino-cli` and runs the PC tests ([workflow](.github/workflows/ci.yml)). The rewritten sketch has not been run on the physical prototype.

## Bench readings

From Table 3 of the project poster: one reading per sensor at room conditions, to confirm wiring and communication. These are **not** calibration or validation results.

| Sensor | Reading | Supply | Current (poster) | Note |
|---|---|---|---|---|
| DHT11 | 26.2 °C, 82 % RH | 5.5 V | 0.3 mA (measuring) | Room air, outside the design range |
| DS18B20 | 22.94 °C (73.29 °F) | 5 V | 1 mA (active) | ~3.3 °C below the DHT11 in the same room; no cross-calibration |
| MQ135 | 711.32 | 5 V | 150 mA | Reported as ppm on the poster; the sensor was not calibrated, so treat it as a raw value |
| HX711 | 306.55 | 5 V | 1.5 mA (active) | Uncalibrated value |
| Pulse Sensor Amped | 35 | 5 V | 4 mA | Not a valid heart rate |
| MAX30102 | 120.68 bpm, SpO2 96 % | 5 V | 4.5 mA | Single reading, not checked against a reference oximeter |

The sensors draw about 161 mA in total, almost all of it the MQ135 heater. With the UNO and LCD backlight added, this stays within what a USB port supplies (500 mA).

## My contribution

- Integrated most of the sensors and wrote the Arduino code that read them.
- Shared soldering, sensor placement and enclosure construction with the team.

The team also spoke informally with parents and doctors, and made a rough cost estimate (under ₹1 lakh if ever commercialised; an estimate only).

## What I learned

- Wiring and reading I2C, 1-Wire, analog and load-cell (HX711) sensors on one microcontroller.
- Why raw sensor output is not a measurement: the MQ135 and HX711 values mean nothing without calibration, and the two temperature sensors read 3.3 °C apart in the same room.
- How far a breadboard prototype is from a medical device: regulated incubators need closed-loop thermal control, alarms and safety testing.

## Limitations

- Breadboard wiring and a cardboard enclosure.
- No calibration against reference instruments.
- Some readings (for example, the Pulse Sensor Amped value of 35) were not valid heart-rate measurements.
- No heater, fan or feedback control. No data logging or remote monitoring, although the poster lists remote monitoring as a goal.
- The original 2024 firmware was not kept; the sketch in this repository is a rewrite.
- Standards looked at during design: ISO 13485 (quality management) and IEEE 2700-2017 (sensor performance parameters). The prototype was not built or tested to either. The safety standard that applies to real infant incubators is IEC 60601-2-19.

## Possible next steps

- Calibrate each sensor against a reference instrument and record the error.
- Add closed-loop temperature control (heater and fan with PID).
- Log readings to SD card or over Wi-Fi (for example, an ESP32) for trend review and remote monitoring.
- Replace the breadboard with a soldered PCB and an enclosure that can be cleaned.

## References (cited on the project poster)

1. S. Sendra, P. Romero-Díaz, J. Navarro-Ortiz, and J. Lloret, "Smart infant incubator based on LoRa networks," in *2018 IEEE/ACS 15th International Conference on Computer Systems and Applications (AICCSA)*, pp. 1–6, 2018.
2. S. B. Utomo, J. F. Irawan, A. Mujibtamala, M. I. Nari, and R. Amalia, "Automatic baby incubator system with fuzzy-PID controller," *IOP Conf. Ser.: Mater. Sci. Eng.*, vol. 1034, p. 012023, Feb. 2021.
3. R. K C N, "Smart infant incubator monitoring and control system using IoT," *International Journal of Creative Research Thoughts*, vol. 12, pp. d786–d791, Mar. 2024.

## Repository contents

```
firmware/siimps/siimps.ino      # reference Arduino UNO sketch (2026 rewrite)
test/host/                      # PC simulation: stub libraries + 21 test scenarios
.github/workflows/ci.yml        # compile for UNO + run tests on every push
images/
├── hardware-sensor-panel.jpg   # labelled sensor panel and LCD
└── hardware-top-view.jpg       # top view of the enclosure during the bench demo
```

![Top view of the enclosure during the bench demonstration](images/hardware-top-view.jpg)
