# ESP32 Firmware

Arduino firmware for the **Smart Gardening System** running on **ESP32-WROOM-32E** (ESP32 DevKitC).

## Hardware & Libraries
- **Board:** ESP32 Dev Module (`ESP32-WROOM-32E`, 4 MB Flash)
- **Libraries:**
  - `Adafruit SH110X` (SH1106 128×64 OLED via I²C `0x3C`)
  - `BH1750` (GY-302 light sensor via I²C `0x23`)
  - `DHT sensor library` (AM2301A / DHT21 on `GPIO12`)
  - Standard ESP32 core libraries: `Wire`, `WiFi`, `HTTPClient`, `time`

## Configuration
Before compiling, create your local config file (do **not** commit real credentials to Git):
1. Copy `config.example.h` to `config.h` (or `secrets.h`).
2. Fill in your `WIFI_SSID`, `WIFI_PASSWORD`, and Google Apps Script Web App `/exec` URL.

## Key Parameters
- `SENSOR_MS = 2000` (2 s sensor polling interval)
- `TELEMETRY_MS = 120000UL` (120 s HTTPS POST interval)
- `AIR_FAIL_LIMIT = 3` (consecutive AM2301A read failures before flagging fault)
- `SOIL_DRY_RAW = 3400` / `SOIL_WET_RAW = 1800` (soil moisture ADC calibration points)

## Flashing & First Check
1. Open `smart_gardening/smart_gardening.ino` in Arduino IDE.
2. Disconnect the 12 V supply (or unplug the 5 V pin) while flashing over USB.
3. Select the ESP32 Dev Module board and serial port, then upload.
4. On boot, confirm all four relay GPIOs (`25`, `33`, `32`, `16`) stay `LOW` and the OLED shows `BOOTING...`.

## Operating Modes
- **AUTO:** Threshold + hysteresis control for pump, fan, halogen heater, and scheduled grow light (`07:00 – 17:00`, UTC+7).
- **MANUAL:** Short-press `SELECT` to pick a load; hold `SELECT` ≥ 800 ms to toggle it.
- **TEST:** Sequentially tests each relay channel; pressing `MODE` stops and turns all four relays off immediately.
- **OK:** Toggles the OLED display on/off without affecting any loads.