# Smart Gardening System

An environmental monitoring and control system built on **ESP32-WROOM-32E**, supporting three operating modes (**AUTO**, **MANUAL**, **TEST**), audible fault alarms, an SH1106 OLED display, and HTTPS telemetry logging to Google Sheets.

## Key Features
- Polls sensors every **2 seconds**: air temperature & humidity (AM2301A), soil moisture (capacitive probe on ADC1), and illuminance (GY-302 BH1750).
- Automatic threshold and hysteresis control for four 12 VDC loads switched via 5 V NPN-driven relays: grow LED light, halogen lamp, water pump, and exhaust fan.
- NTP-synced lighting schedule (UTC+7): **07:00 – 17:00**.
- Local controls via three pushbuttons (`MODE`, `SELECT`, `OK`), an SH1106 OLED display (I²C `0x3C`), and an alarm buzzer.
- Sends telemetry (14 JSON fields) to Google Apps Script / Google Sheets every **120 seconds**, while retaining local operation when Wi-Fi is unavailable.

## ESP32 GPIO Pinout
| GPIO | Connection | Function |
| :--- | :--- | :--- |
| 12 | AM2301A | 1-wire data (`DHTPIN`) |
| 34 | Soil moisture probe | `ADC1_CH6` (analog) |
| 21 / 22 | SDA / SCL | Shared I²C bus (BH1750 `0x23`, OLED `0x3C`) |
| 17 / 18 / 19 | Pushbuttons | `MODE`, `SELECT`, `OK` (`INPUT_PULLUP`) |
| 23 | Buzzer | Transistor-driven alarm output |
| 25 / 33 / 32 / 16 | RL1 – RL4 | Grow LED, halogen lamp, pump, fan (active `HIGH`) |

## Power Supply
- 12 VDC adapter feeding the loads through relay contacts, stepped down via an LM2596S buck converter to 5 V (ESP32, relays, buzzer) and 3.3 V (sensors, OLED).

## Repository Structure
- `firmware/` – Arduino firmware for ESP32 (keep Wi-Fi credentials and endpoint URLs in local config files, not committed to the repo).
- `hardware/` – Schematics, wiring photos, and mechanical enclosure specs.
- `backend/` – Google Apps Script handlers (`doPost()`, `doGet()`).
- `docs/` – Project reports and specifications (`smart-gardening-report.pdf`).

## Quick Start
1. Install the required libraries in Arduino IDE (including `Adafruit_SH110X` and the sensor/I²C libraries).
2. Add your Wi-Fi credentials and Google Apps Script endpoint to your local configuration.
3. Flash the firmware to the ESP32 and verify all relays are `LOW` before applying 12 V power to the loads.