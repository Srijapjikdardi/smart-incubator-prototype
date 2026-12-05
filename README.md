# Smart Infant Incubator Parameter Monitoring System (SIIMPS)

A low-cost student prototype that monitors infant-incubator conditions with an Arduino UNO and raises a buzzer alert when a reading leaves its target range.

> **Status:** Second-year team prototype, documentation only. The physical build is held by the college, and the Arduino source code is not in this repository.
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
- Standards looked at during design: ISO 13485 (quality management) and IEEE 2700-2017 (sensor performance parameters). The prototype was not built or tested to either. The safety standard that applies to real infant incubators is IEC 60601-2-19.

## Possible next steps

- Calibrate each sensor against a reference instrument and record the error.
- Add closed-loop temperature control (heater and fan with PID).
- Log readings to SD card or over Wi-Fi (for example, an ESP32) for trend review.
- Replace the breadboard with a soldered PCB and an enclosure that can be cleaned.

## Repository contents

```
images/
├── hardware-sensor-panel.jpg   # labelled sensor panel and LCD
└── hardware-top-view.jpg       # top view of the enclosure during the bench demo
```

![Top view of the enclosure during the bench demonstration](images/hardware-top-view.jpg)
