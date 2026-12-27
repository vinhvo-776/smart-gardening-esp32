#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>

#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <DHT.h>
#include <BH1750.h>

// ---------------- CAU HINH WI-FI & GOOGLE APPS SCRIPT ----------------
const char* WIFI_SSID     = "Wifiname";
const char* WIFI_PASSWORD = "Wifipassword";
const char* SHEETS_URL    = "https://script.google.com/macros/....../exec"; //sheetURL:the one that end with /exec 

const long  GMT_OFFSET_SEC      = 7 * 3600; // UTC+7
const int   DAYLIGHT_OFFSET_SEC = 0;

// ---------------- CHAN GPIO ----------------
const int PIN_SDA = 21;
const int PIN_SCL = 22;

#define DHTPIN    12
#define DHTTYPE   DHT21 // AM2301A
const int PIN_SOIL_ADC = 34;

// Nut nhan (INPUT_PULLUP -> nhan = LOW)
const int PIN_BTN_OK     = 19;
const int PIN_BTN_SELECT = 18;
const int PIN_BTN_MODE   = 17;

// Relay (Active HIGH) & Buzzer
const int PIN_RELAY_GROW = 25; // RL1
const int PIN_RELAY_HAL  = 33; // RL2
const int PIN_RELAY_PUMP = 32; // RL3
const int PIN_RELAY_FAN  = 16; // RL4
const int PIN_BUZZER     = 23;

const uint8_t RELAY_ON  = HIGH;
const uint8_t RELAY_OFF = LOW;

// ---------------- HIEU CHUAN DAT & NGUONG ----------------
const int SOIL_DRY_RAW = 3400;  // I obtain the dry and wet reference readings from the Serial Monitor
const int SOIL_WET_RAW = 1800;  // so the MCU can determine soil wetness and map the values to a moisture percentage

const float SOIL_PUMP_ON_PCT   = 35.0f;
const float SOIL_PUMP_OFF_PCT  = 55.0f;

const float TEMP_FAN_ON_C      = 32.0f;
const float TEMP_FAN_OFF_C     = 30.0f;
const float HUM_FAN_ON_PCT     = 85.0f;
const float HUM_FAN_OFF_PCT    = 80.0f;

const float TEMP_HAL_ON_C      = 18.0f;
const float TEMP_HAL_OFF_C     = 22.0f;

const float LUX_GROW_ON        = 2000.0f;
const float LUX_GROW_OFF       = 3000.0f;
const unsigned long GROW_HOLD_MS = 300000UL;

// DHT debounce: so lan loi lien tiep truoc khi coi la mat ket noi
const int AIR_FAIL_LIMIT = 3;

// ---------------- CHU KY ----------------
const unsigned long SENSOR_MS         = 2000UL;
const unsigned long TELEMETRY_MS      = 120000UL;
const unsigned long WIFI_RETRY_MS     = 10000UL;
const unsigned long DEBOUNCE_MS       = 50UL;
const unsigned long ALARM_PERIOD_MS   = 2000UL;
const unsigned long ALARM_BEEP_MS     = 150UL;
const unsigned long CLICK_BEEP_MS     = 70UL;
const unsigned long TEST_STEP_MS      = 2000UL;
const unsigned long MANUAL_LONG_PRESS_MS = 800UL;

// ---------------- DOI TUONG & TRANG THAI ----------------
Adafruit_SH1106G display(128, 64, &Wire, -1);
DHT dht(DHTPIN, DHTTYPE);
BH1750 lightMeter(0x23);

enum Mode { MODE_AUTO = 0, MODE_MANUAL = 1, MODE_TEST = 2 };
enum DeviceId { DEV_PUMP = 0, DEV_FAN = 1, DEV_GROW = 2, DEV_HAL = 3 };

Mode activeMode  = MODE_AUTO;
Mode pendingMode = MODE_AUTO;
DeviceId selectedDev = DEV_PUMP;

bool testRunning = false;
bool oledOk = false;
bool oledPowerOn = true;
bool bh1750Ok = false;

float airTemp = NAN, airHum = NAN, soilPct = NAN, luxVal = NAN;
int soilRaw = 0;
bool airOk = false, soilOk = false, luxOk = false, timeValid = false;
int airFailCount = 0;

bool pumpOn = false, fanOn = false, growOn = false, halOn = false;
unsigned long lowLightAccumMs = 0;
unsigned long lastSensorMs = 0;
unsigned long lastTelemetryMs = 0;
unsigned long lastWifiRetryMs = 0;
unsigned long lastTestStepMs = 0;
bool ntpRequested = false;

unsigned long clickBeepUntilMs = 0;
unsigned long alarmCycleStartMs = 0;
bool alarmActivePrev = false;
bool alarmAcked = false;

struct ButtonState {
  int pin;
  int lastReading;
  int stableState;
  unsigned long lastChangeMs;
  bool longPressFired;
  bool pressedThisIteration;
  bool releasedThisIteration;
};

ButtonState btnOk     = {PIN_BTN_OK,     HIGH, HIGH, 0, false, false, false};
ButtonState btnSelect = {PIN_BTN_SELECT, HIGH, HIGH, 0, false, false, false};
ButtonState btnMode   = {PIN_BTN_MODE,   HIGH, HIGH, 0, false, false, false};

const char* modeName(Mode m) {
  switch (m) {
    case MODE_AUTO:   return "AUTO";
    case MODE_MANUAL: return "MAN";
    case MODE_TEST:   return "TEST";
  }
  return "AUTO";
}

const char* devName(DeviceId d) {
  switch (d) {
    case DEV_PUMP: return "PUMP";
    case DEV_FAN:  return "FAN";
    case DEV_GROW: return "GROW";
    case DEV_HAL:  return "HAL";
  }
  return "?";
}

bool deviceState(DeviceId d) {
  switch (d) {
    case DEV_PUMP: return pumpOn;
    case DEV_FAN:  return fanOn;
    case DEV_GROW: return growOn;
    case DEV_HAL:  return halOn;
  }
  return false;
}

bool hasSensorError() {
  return (!airOk) || (!soilOk) || (bh1750Ok && !luxOk);
}

void triggerClickBeep(unsigned long now) {
  clickBeepUntilMs = now + CLICK_BEEP_MS;
}

void updateAlarmState() {
  if (!hasSensorError()) {
    alarmAcked = false;
  }
}

void updateBuzzer(unsigned long now) {
  bool err = hasSensorError();
  if (err && !alarmActivePrev) {
    alarmCycleStartMs = now;
  }
  alarmActivePrev = err;

  bool alarmTone = false;
  if (err && !alarmAcked) {
    unsigned long phase = (now - alarmCycleStartMs) % ALARM_PERIOD_MS;
    alarmTone = (phase < ALARM_BEEP_MS);
  }

  bool clickTone = (now < clickBeepUntilMs);
  digitalWrite(PIN_BUZZER, (alarmTone || clickTone) ? HIGH : LOW);
}

void applyRelays() {
  digitalWrite(PIN_RELAY_PUMP, pumpOn ? RELAY_ON : RELAY_OFF);
  digitalWrite(PIN_RELAY_FAN,  fanOn  ? RELAY_ON : RELAY_OFF);
  digitalWrite(PIN_RELAY_GROW, growOn ? RELAY_ON : RELAY_OFF);
  digitalWrite(PIN_RELAY_HAL,  halOn  ? RELAY_ON : RELAY_OFF);
}

void allRelaysOff() {
  pumpOn = false;
  fanOn  = false;
  growOn = false;
  halOn  = false;
  applyRelays();
}

void setTestRelay(DeviceId dev) {
  pumpOn = (dev == DEV_PUMP);
  fanOn  = (dev == DEV_FAN);
  growOn = (dev == DEV_GROW);
  halOn  = (dev == DEV_HAL);
  applyRelays();
}

void toggleSelectedDevice() {
  switch (selectedDev) {
    case DEV_PUMP: pumpOn = !pumpOn; break;
    case DEV_FAN:  fanOn  = !fanOn;  break;
    case DEV_GROW: growOn = !growOn; break;
    case DEV_HAL:  halOn  = !halOn;  break;
  }
  applyRelays();
  Serial.printf("[MANUAL] Toggle %s -> P:%d F:%d G:%d H:%d\n",
                devName(selectedDev), pumpOn, fanOn, growOn, halOn);
}

void setOledPower(bool on) {
  oledPowerOn = on;
  if (!oledOk) return;

  if (on) {
    display.oled_command(SH110X_DISPLAYON);
  } else {
    display.clearDisplay();
    display.display(); // Xoa buffer cho man hinh den hoan toan
    display.oled_command(SH110X_DISPLAYOFF);
  }
}

void ensureWiFi(unsigned long now) {
  if (WiFi.status() == WL_CONNECTED) {
    if (!ntpRequested) {
      configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, "pool.ntp.org", "time.nist.gov");
      ntpRequested = true;
    }
    struct tm timeinfo;
    timeValid = getLocalTime(&timeinfo, 10);
    return;
  }

  timeValid = false;
  if (lastWifiRetryMs == 0 || (now - lastWifiRetryMs >= WIFI_RETRY_MS)) {
    lastWifiRetryMs = now;
    ntpRequested = false;
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
}

int getMinutesOfDay() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 10)) {
    timeValid = false;
    return -1;
  }
  timeValid = true;
  return timeinfo.tm_hour * 60 + timeinfo.tm_min;
}

void readSensors() {
  // --- DHT (co debounce) ---
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  bool dhtOk = !(isnan(t) || isnan(h));
  if (dhtOk) {
    airTemp = t;
    airHum  = h;
    airFailCount = 0;
    airOk = true;
  } else {
    airFailCount++;
    if (airFailCount >= AIR_FAIL_LIMIT) {
      airOk = false;
    }
  }

  // --- DAT ---
  soilRaw = analogRead(PIN_SOIL_ADC);
  soilOk = (soilRaw > 0 && soilRaw < 4095);
  if (soilOk) {
    float pct = 100.0f * (float)(soilRaw - SOIL_DRY_RAW) /
                (float)(SOIL_WET_RAW - SOIL_DRY_RAW);
    if (pct < 0.0f)   pct = 0.0f;
    if (pct > 100.0f) pct = 100.0f;
    soilPct = pct;
  }

  // --- ANH SANG ---
  if (bh1750Ok) {
    float lx = lightMeter.readLightLevel();
    luxOk = (lx >= 0.0f && !isnan(lx));
    if (luxOk) luxVal = lx;
  } else {
    luxOk = false;
  }

  updateAlarmState();
}

void runAutoControl(unsigned long dtMs) {
  if (!soilOk) pumpOn = false;
  else if (soilPct <= SOIL_PUMP_ON_PCT) pumpOn = true;
  else if (soilPct >= SOIL_PUMP_OFF_PCT) pumpOn = false;

  if (!airOk) fanOn = false;
  else if (airTemp >= TEMP_FAN_ON_C || airHum >= HUM_FAN_ON_PCT) fanOn = true;
  else if (airTemp <= TEMP_FAN_OFF_C && airHum <= HUM_FAN_OFF_PCT) fanOn = false;

  if (!airOk) halOn = false;
  else if (airTemp <= TEMP_HAL_ON_C) halOn = true;
  else if (airTemp >= TEMP_HAL_OFF_C) halOn = false;

  if (dtMs > 0) {
    int mins = getMinutesOfDay();
    bool inWindow = timeValid && (mins >= 420 && mins < 1020);
    if (!inWindow || !luxOk) {
      lowLightAccumMs = 0;
      growOn = false;
    } else {
      if (luxVal < LUX_GROW_ON) {
        lowLightAccumMs += dtMs;
        if (lowLightAccumMs >= GROW_HOLD_MS) growOn = true;
      } else {
        lowLightAccumMs = 0;
        if (luxVal >= LUX_GROW_OFF) growOn = false;
      }
    }
  }

  applyRelays();
}

void runTestMode(unsigned long now) {
  if (!testRunning) return;
  if (now - lastTestStepMs >= TEST_STEP_MS) {
    lastTestStepMs = now;
    selectedDev = (DeviceId)((selectedDev + 1) % 4);
    setTestRelay(selectedDev);
  }
}

// ---------------- BUTTON HANDLING ----------------

void updateButton(ButtonState &b, unsigned long now) {
  b.pressedThisIteration  = false;
  b.releasedThisIteration = false;

  int r = digitalRead(b.pin);
  if (r != b.lastReading) {
    b.lastReading = r;
    b.lastChangeMs = now;
  }
  if ((now - b.lastChangeMs) >= DEBOUNCE_MS && r != b.stableState) {
    b.stableState = r;
    if (r == LOW) {
      b.pressedThisIteration = true;
      b.longPressFired = false;
    } else {
      b.releasedThisIteration = true;
    }
  }
}

void activateMode(Mode target, unsigned long now) {
  activeMode = target;
  lowLightAccumMs = 0;

  if (activeMode == MODE_AUTO) {
    testRunning = false;
    runAutoControl(0);
  } else if (activeMode == MODE_MANUAL) {
    testRunning = false;
  } else if (activeMode == MODE_TEST) {
    testRunning = false;
    allRelaysOff();
  }
  Serial.printf("[ACTIVE MODE] -> %s\n", modeName(activeMode));
  (void)now;
}

void handleButtons(unsigned long now) {
  updateButton(btnOk, now);
  updateButton(btnSelect, now);
  updateButton(btnMode, now);

  // --- MODE: xoay vong che do cho xac nhan ---
  if (btnMode.pressedThisIteration) {
    pendingMode = (Mode)((pendingMode + 1) % 3);
    Serial.printf("[PENDING MODE] -> %s (press SELECT to confirm)\n",
                  modeName(pendingMode));

    // FIX (Cach 2): Neu dang o TEST ma nguoi dung bam MODE de roi di
    // -> dung test ngay lap tuc, tat het relay, khong doi SELECT xac nhan.
    if (activeMode == MODE_TEST && pendingMode != MODE_TEST) {
      testRunning = false;
      allRelaysOff();
      Serial.println("[TEST] Stopped immediately (leaving TEST via MODE)");
    }

    triggerClickBeep(now);
  }

  // --- SELECT ---
  if (activeMode != MODE_MANUAL) {
    if (btnSelect.pressedThisIteration) {
      if (hasSensorError() && !alarmAcked) {
        alarmAcked = true;
        Serial.println("[ALARM] Silenced by SELECT");
      } else if (pendingMode != activeMode) {
        activateMode(pendingMode, now);
      } else if (activeMode == MODE_TEST) {
        if (!testRunning) {
          testRunning = true;
          selectedDev = DEV_PUMP;
          lastTestStepMs = now;
          setTestRelay(selectedDev);
          Serial.println("[TEST] Started by SELECT");
        } else {
          selectedDev = (DeviceId)((selectedDev + 1) % 4);
          lastTestStepMs = now;
          setTestRelay(selectedDev);
          Serial.printf("[TEST] Step -> dev=%s\n", devName(selectedDev));
        }
      }
      triggerClickBeep(now);
    }
  } else {
    // MANUAL: nhan giu SELECT = toggle relay; nha ngan = doi thiet bi / xac nhan mode
    if (btnSelect.stableState == LOW && !btnSelect.longPressFired &&
        (now - btnSelect.lastChangeMs) >= MANUAL_LONG_PRESS_MS) {
      btnSelect.longPressFired = true;
      toggleSelectedDevice();
      triggerClickBeep(now);
    }
    if (btnSelect.releasedThisIteration && !btnSelect.longPressFired) {
      if (hasSensorError() && !alarmAcked) {
        alarmAcked = true;
        Serial.println("[ALARM] Silenced by SELECT");
      } else if (pendingMode != activeMode) {
        activateMode(pendingMode, now);
      } else {
        selectedDev = (DeviceId)((selectedDev + 1) % 4);
        Serial.printf("[MANUAL] Select dev=%s\n", devName(selectedDev));
      }
      triggerClickBeep(now);
    }
  }

  // --- OK: bat/tat OLED ---
  if (btnOk.pressedThisIteration) {
    setOledPower(!oledPowerOn);
    if (oledPowerOn) {
      drawDisplay(); // Ve lai ngay lap tuc khi vua mo man hinh
    }
    Serial.printf("[OLED] %s\n", oledPowerOn ? "ON" : "OFF");
    triggerClickBeep(now);
  }
}

// ---------------- HIEN THI ----------------

void drawDisplay() {
  if (!oledOk || !oledPowerOn) return;
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  char buf[32];

  // Dong 0: che do + canh bao. Nhan NEXT: cho biet day la che do xem truoc.
  display.setCursor(0, 0);
  snprintf(buf, sizeof(buf), "ACT:%s NXT:%s %s",
           modeName(activeMode), modeName(pendingMode),
           hasSensorError() ? (alarmAcked ? "MUTE" : "ERR") : "");
  display.print(buf);

  display.setCursor(0, 12);
  if (airOk) {
    snprintf(buf, sizeof(buf), "T:%.1fC H:%.0f%%", airTemp, airHum);
    display.print(buf);
  } else {
    display.print("T:ERR  H:ERR");
  }

  display.setCursor(0, 24);
  if (soilOk) {
    snprintf(buf, sizeof(buf), "Soil:%.0f%% (%d)", soilPct, soilRaw);
    display.print(buf);
  } else {
    display.print("Soil:ERR");
  }

  display.setCursor(0, 36);
  if (luxOk) {
    snprintf(buf, sizeof(buf), "Lux:%.0f", luxVal);
    display.print(buf);
  } else {
    display.print("Lux:ERR");
  }

  display.setCursor(0, 46);
  if (activeMode == MODE_TEST) {
    snprintf(buf, sizeof(buf), "TST:%s %s", devName(selectedDev),
             testRunning ? "RUN" : "WAIT");
    display.print(buf);
  } else if (activeMode == MODE_MANUAL) {
    snprintf(buf, sizeof(buf), "MAN:%s %s", devName(selectedDev),
             deviceState(selectedDev) ? "ON " : "OFF");
    display.print(buf);
  } else {
    snprintf(buf, sizeof(buf), "W:%s NTP:%d",
             WiFi.status() == WL_CONNECTED ? "OK" : "NO",
             timeValid ? 1 : 0);
    display.print(buf);
  }

  display.setCursor(0, 56);
  snprintf(buf, sizeof(buf), "P:%d F:%d G:%d H:%d",
           pumpOn, fanOn, growOn, halOn);
  display.print(buf);

  display.display();
}

// ---------------- TELEMETRY ----------------

bool sendTelemetry() {
  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(5000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setReuse(false);

  if (!http.begin(client, SHEETS_URL)) return false;
  http.addHeader("Content-Type", "application/json");

  String payload = "{";
  payload += "\"mode\":\"" + String(modeName(activeMode)) + "\",";
  payload += "\"pendingMode\":\"" + String(modeName(pendingMode)) + "\",";
  payload += "\"testRunning\":" + String(testRunning ? "true" : "false") + ",";
  payload += "\"timeValid\":" + String(timeValid ? "true" : "false") + ",";
  payload += "\"sensorError\":" + String(hasSensorError() ? "true" : "false") + ",";
  payload += "\"alarmAcked\":" + String(alarmAcked ? "true" : "false") + ",";
  payload += "\"temp\":" + (airOk ? String(airTemp, 1) : "null") + ",";
  payload += "\"hum\":" + (airOk ? String(airHum, 1) : "null") + ",";
  payload += "\"soil\":" + (soilOk ? String(soilPct, 1) : "null") + ",";
  payload += "\"lux\":" + (luxOk ? String(luxVal, 1) : "null") + ",";
  payload += "\"pump\":" + String(pumpOn ? "true" : "false") + ",";
  payload += "\"fan\":" + String(fanOn ? "true" : "false") + ",";
  payload += "\"grow\":" + String(growOn ? "true" : "false") + ",";
  payload += "\"hal\":" + String(halOn ? "true" : "false");
  payload += "}";

  int code = http.POST(payload);
  Serial.printf("[SHEETS] POST code=%d\n", code);
  http.end();

  return (code > 0 && code < 400);
}

// ---------------- SETUP / LOOP ----------------

void setup() {
  Serial.begin(115200);

  pinMode(PIN_RELAY_PUMP, OUTPUT);
  pinMode(PIN_RELAY_FAN,  OUTPUT);
  pinMode(PIN_RELAY_GROW, OUTPUT);
  pinMode(PIN_RELAY_HAL,  OUTPUT);
  pinMode(PIN_BUZZER,     OUTPUT);
  applyRelays();
  digitalWrite(PIN_BUZZER, LOW);

  pinMode(PIN_BTN_OK,     INPUT_PULLUP);
  pinMode(PIN_BTN_SELECT, INPUT_PULLUP);
  pinMode(PIN_BTN_MODE,   INPUT_PULLUP);

  Wire.begin(PIN_SDA, PIN_SCL);
  delay(250);

  oledOk = display.begin(0x3C, true);
  if (oledOk) {
    setOledPower(true);
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SH110X_WHITE);
    display.setCursor(0, 0);
    display.println("BOOTING...");
    display.display();
  }

  bh1750Ok = lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE);
  dht.begin();
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_SOIL_ADC, ADC_11db);

  unsigned long now = millis();
  ensureWiFi(now);
  readSensors();
  runAutoControl(SENSOR_MS);
  updateBuzzer(now);
  drawDisplay();

  lastSensorMs    = now;
  lastTelemetryMs = now;
  lastTestStepMs  = now;
}

void loop() {
  unsigned long now = millis();

  handleButtons(now);
  updateBuzzer(now);
  ensureWiFi(now);

  if (activeMode == MODE_TEST) {
    runTestMode(now);
  }

  if (now - lastSensorMs >= SENSOR_MS) {
    lastSensorMs = now;
    readSensors();
    if (activeMode == MODE_AUTO) {
      runAutoControl(SENSOR_MS);
    }
    Serial.printf("ACT:%s NXT:%s TST:%d T:%.1f H:%.1f Soil:%.1f(%d) Lux:%.1f "
                  "Err:%d Ack:%d | P:%d F:%d G:%d H:%d\n",
                  modeName(activeMode), modeName(pendingMode), testRunning,
                  airTemp, airHum, soilPct, soilRaw, luxVal,
                  hasSensorError(), alarmAcked, pumpOn, fanOn, growOn, halOn);
    drawDisplay();
  }

  if (now - lastTelemetryMs >= TELEMETRY_MS) {
    if (WiFi.status() == WL_CONNECTED) {
      lastTelemetryMs = now;
      sendTelemetry();
    }
  }
}