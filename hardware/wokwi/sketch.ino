#include <Wire.h>
#include <DHT.h>
#include <RTClib.h>
#include <LiquidCrystal_I2C.h>
#include <EEPROM.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// -------- Pins --------
#define DHT_PIN 4
#define DHT_TYPE DHT22

#define BTN_MENU 26
#define BTN_SELECT 27
#define BTN_ACK 14

#define LED_BLUE 19
#define LED_RED 18
#define LED_GREEN 23
#define LED_YELLOW 13

#define POT_HR 34
#define POT_SPO2 35
#define POT_RESP 32

#define BUZZER 25

// -------- Objects --------
DHT dht(DHT_PIN, DHT_TYPE);
RTC_DS1307 rtc;
LiquidCrystal_I2C lcd(0x27, 16, 2);

// -------- Patient --------
bool hasReading = false;

float temperature = 0;
int heartRate = 0;
int spo2 = 0;
int respiration = 0;

int patientStatus = 0;
int previousStatus = -1;

bool sensorError = false;
bool rtcReady = false;
bool alarmMuted = false;

// -------- Timing --------
unsigned long lastRead = 0;
unsigned long lastDisplay = 0;

const unsigned long READ_INTERVAL = 2000;
const unsigned long DISPLAY_INTERVAL = 300;
const unsigned long DEBOUNCE_DELAY = 40;
const unsigned long LONG_PRESS_TIME = 2000;

// -------- Pages --------
// 0 HOME
// 1 VITALS
// 2 ALERTS
// 3 STATISTICS
// 4 RECORDS
// SETTINGS is a separate mode.

byte currentPage = 0;
const byte TOTAL_PAGES = 5;

bool settingsMode = false;
byte selectedSetting = 0;

unsigned long messageUntil = 0;

// -------- Alert Limits --------
int heartHighLimit = 100;
int spo2LowLimit = 94;
int respirationHighLimit = 20;
float temperatureHighLimit = 37.5;

// -------- EEPROM --------
struct SavedSettings {
  byte marker;
  int heart;
  int spo2;
  int respiration;
  float temperature;
};

const byte EEPROM_MARKER = 0xA7;

void loadSettings() {
  SavedSettings saved;
  EEPROM.get(0, saved);

  if (
    saved.marker == EEPROM_MARKER &&
    saved.heart >= 50 && saved.heart <= 150 &&
    saved.spo2 >= 90 && saved.spo2 <= 99 &&
    saved.respiration >= 12 && saved.respiration <= 30 &&
    saved.temperature >= 36.0 &&
    saved.temperature <= 39.0
  ) {
    heartHighLimit = saved.heart;
    spo2LowLimit = saved.spo2;
    respirationHighLimit = saved.respiration;
    temperatureHighLimit = saved.temperature;
  }
}

void saveSettings() {
  SavedSettings saved;

  saved.marker = EEPROM_MARKER;
  saved.heart = heartHighLimit;
  saved.spo2 = spo2LowLimit;
  saved.respiration = respirationHighLimit;
  saved.temperature = temperatureHighLimit;

  EEPROM.put(0, saved);
  EEPROM.commit();

  Serial.println(F("SETTINGS SAVED TO EEPROM"));
}

// -------- Button Variables --------
const byte buttonPins[3] = {
  BTN_MENU, BTN_SELECT, BTN_ACK
};

bool lastReading[3] = {HIGH, HIGH, HIGH};
bool stableState[3] = {HIGH, HIGH, HIGH};

unsigned long lastChange[3] = {0, 0, 0};
unsigned long pressStart[3] = {0, 0, 0};

// -------- Statistics --------
bool hasStatistics = false;

int minHR = 999;
int maxHR = 0;

long hrSum = 0;
unsigned long sampleCount = 0;

float minTemp = 100;
float maxTemp = -100;

char lastAlertText[17] = "NO DATA";

// -------- LCD Helper --------
void printLine(byte row, const char* message) {
  lcd.setCursor(0, row);

  byte i = 0;

  while (i < 16 && message[i] != '\0') {
    lcd.write(message[i]);
    i++;
  }

  while (i < 16) {
    lcd.write(' ');
    i++;
  }
}

// -------- Status Text --------
const char* getStatusText() {
  if (!hasReading) return "NO DATA";
  switch (patientStatus) {
    case 0: return "NORMAL";
    case 1: return "WARNING";
    case 2: return "CRITICAL";
    case 3: return "SENSOR ERROR";
  }
  return "UNKNOWN";
}

const char* getShortStatus() {
  if (!hasReading) return "NO DATA";
  switch (patientStatus) {
    case 0: return "NORMAL";
    case 1: return "WARNING";
    case 2: return "CRITICAL";
    case 3: return "SENS ERR";
  }
  return "UNKNOWN";
}

// -------- Current Time --------
void getCurrentTime(char* buffer, size_t size) {
  if (rtcReady) {
    DateTime now = rtc.now();

    snprintf(
      buffer,
      size,
      "%04d-%02d-%02d %02d:%02d:%02d",
      now.year(),
      now.month(),
      now.day(),
      now.hour(),
      now.minute(),
      now.second()
    );
  } else {
    strncpy(buffer, "RTC_NOT_READY", size);
    buffer[size - 1] = '\0';
  }
}

// -------- Patient Statistics --------
void updateStatistics() {
  if (!hasStatistics) {
    minHR = heartRate;
    maxHR = heartRate;
    minTemp = temperature;
    maxTemp = temperature;
    hasStatistics = true;
  }
  if (heartRate < minHR) minHR = heartRate;
  if (heartRate > maxHR) maxHR = heartRate;
  if (!sensorError) {
    if (temperature < minTemp) minTemp = temperature;
    if (temperature > maxTemp) maxTemp = temperature;
  }
  hrSum += heartRate;
  sampleCount++;
}

// -------- Serial Monitor --------
void printSerialData() {
  Serial.println(F("--------------------"));
  Serial.print(F("Patient: "));
  Serial.println("P001");

  if (sensorError) {
    Serial.println(F("SENSOR INPUT ERROR"));
  } else {
    Serial.print(F("Temperature: "));
    Serial.print(temperature, 1);
    Serial.println(F(" C"));
  }

  Serial.print(F("Heart Rate: "));
  Serial.println(heartRate);

  Serial.print(F("SpO2: "));
  Serial.print(spo2);
  Serial.println('%');

  Serial.print(F("Respiration: "));
  Serial.println(respiration);

  Serial.print(F("Status: "));
  Serial.println(getStatusText());

  if (rtcReady) {
    DateTime now = rtc.now();

    Serial.print(F("Time: "));

    if (now.hour() < 10) Serial.print('0');
    Serial.print(now.hour());
    Serial.print(':');

    if (now.minute() < 10) Serial.print('0');
    Serial.print(now.minute());
    Serial.print(':');

    if (now.second() < 10) Serial.print('0');
    Serial.println(now.second());
  }

  Serial.println(F("--------------------"));
}

// -------- Alerts --------
void updateAlerts() {
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_BLUE, LOW);

  if (!hasReading) {
    noTone(BUZZER);
    return;
  }

  if (patientStatus == 3) {
    digitalWrite(LED_BLUE, HIGH);

    if (!alarmMuted) tone(BUZZER, 1000);
    else noTone(BUZZER);

  } else if (patientStatus == 2) {
    digitalWrite(LED_RED, HIGH);

    if (!alarmMuted) tone(BUZZER, 1500);
    else noTone(BUZZER);

  } else if (patientStatus == 1) {
    digitalWrite(LED_YELLOW, HIGH);

    if (!alarmMuted) tone(BUZZER, 800);
    else noTone(BUZZER);

  } else {
    digitalWrite(LED_GREEN, HIGH);
    noTone(BUZZER);
  }
}

// -------- Normal Beep --------
void normalBeep() {
  static unsigned long previousTime = 0;
  static unsigned long beepTime = 0;
  static byte beepStage = 0;

  if (!hasReading || patientStatus != 0 || alarmMuted) {
    beepStage = 0;
    previousTime = millis();
    return;
  }

  unsigned long now = millis();

  if (beepStage == 0) {
    if (now - previousTime >= 3000) {
      tone(BUZZER, 1100);
      beepTime = now;
      beepStage = 1;
    }
  } else if (beepStage == 1) {
    if (now - beepTime >= 100) {
      noTone(BUZZER);
      beepTime = now;
      beepStage = 2;
    }
  } else if (beepStage == 2) {
    if (now - beepTime >= 120) {
      tone(BUZZER, 1100);
      beepTime = now;
      beepStage = 3;
    }
  } else if (beepStage == 3) {
    if (now - beepTime >= 100) {
      noTone(BUZZER);
      previousTime = now;
      beepStage = 0;
    }
  }
}

// -------- Read Sensors --------
void readSensors() {
  temperature = dht.readTemperature();
  const int rawHR = analogRead(POT_HR);
  const int rawSpO2 = analogRead(POT_SPO2);
  const int rawResp = analogRead(POT_RESP);
  heartRate = map(rawHR, 0, 1023, 40, 180);
  spo2 = map(rawSpO2, 0, 1023, 80, 100);
  respiration = map(rawResp, 0, 1023, 8, 40);

  hasReading = true;
  // Endpoint readings are treated as an open analog input in this demo.
  sensorError = isnan(temperature) || rawHR <= 1 || rawHR >= 1022 ||
                rawSpO2 <= 1 || rawSpO2 >= 1022 ||
                rawResp <= 1 || rawResp >= 1022;
  patientStatus = 0;

  if (sensorError) {
    patientStatus = 3;
  } else if (
    temperature < 35 || temperature > 39 ||
    heartRate < 40 || heartRate > 150 ||
    spo2 < 90 || respiration < 8 || respiration > 30
  ) {
    patientStatus = 2;
  } else if (
    temperature < 36 || temperature > temperatureHighLimit ||
    heartRate < 50 || heartRate > heartHighLimit ||
    spo2 < spo2LowLimit ||
    respiration < 12 || respiration > respirationHighLimit
  ) {
    patientStatus = 1;
  }

  if (patientStatus != previousStatus) {
    alarmMuted = false;
    if (patientStatus == 0) noTone(BUZZER);
    previousStatus = patientStatus;
    strncpy(lastAlertText, getStatusText(), sizeof(lastAlertText) - 1);
    lastAlertText[sizeof(lastAlertText) - 1] = 0;
  }

  updateStatistics();
  updateAlerts();
  printSerialData();
}

// -------- Display HOME --------
void displayHome() {
  char line[17];
  char tempText[8];

  snprintf(
    line,
    sizeof(line),
    "%s %s",
    "P001",
    getShortStatus()
  );

  printLine(0, line);

  if (!hasReading) {
    printLine(1, "WAIT FOR SAMPLE");
  } else if (sensorError) {
    printLine(1, "SENSOR INPUT ERR");
  } else {
    dtostrf(temperature, 4, 1, tempText);

    snprintf(
      line,
      sizeof(line),
      "T%s HR%d%s",
      tempText,
      heartRate,
      alarmMuted ? " M" : ""
    );

    printLine(1, line);
  }
}

// -------- Display VITALS --------
void displayVitals() {
  char line[17];
  char tempText[8];

  snprintf(
    line,
    sizeof(line),
    "HR:%d O2:%d%%",
    heartRate,
    spo2
  );

  printLine(0, line);

  if (!hasReading) {
    printLine(1, "WAIT FOR SAMPLE");
  } else if (sensorError) {
    printLine(1, "SENSOR INPUT ERR");
  } else {
    dtostrf(temperature, 4, 1, tempText);

    snprintf(
      line,
      sizeof(line),
      "T:%s R:%d",
      tempText,
      respiration
    );

    printLine(1, line);
  }
}

// -------- Display ALERTS --------
void displayAlerts() {
  char line[17];

  snprintf(
    line,
    sizeof(line),
    "NOW:%s",
    getShortStatus()
  );

  printLine(0, line);

  snprintf(
    line,
    sizeof(line),
    "LAST:%.10s",
    lastAlertText
  );

  printLine(1, line);
}

// -------- Display STATISTICS --------
void displayStatistics() {
  char line[17];

  if (!hasStatistics) {
    printLine(0, "NO STATISTICS");
    printLine(1, "WAIT FOR DATA");
    return;
  }

  snprintf(
    line,
    sizeof(line),
    "HR %d-%d",
    minHR,
    maxHR
  );

  printLine(0, line);

  snprintf(
    line,
    sizeof(line),
    "AVG HR:%ld",
    hrSum / sampleCount
  );

  printLine(1, line);
}

// -------- Display RECORDS --------
void displayRecords() {
  char line[17];
  if (!hasStatistics || sampleCount == 0) {
    printLine(0, "TREND: WAIT DATA");
    printLine(1, "NO SAMPLES YET");
    return;
  }
  snprintf(line, sizeof(line), "HR:%d-%d N:%lu", minHR, maxHR, sampleCount);
  printLine(0, line);
  if (sensorError) {
    printLine(1, "SENSOR INPUT ERR");
  } else {
    char tempText[8];
    dtostrf(minTemp, 4, 1, tempText);
    snprintf(line, sizeof(line), "Tmin:%sC", tempText);
    printLine(1, line);
  }
}

// -------- Display SETTINGS --------
void displaySettings() {
  char line[17];
  char valueText[8];

  if (selectedSetting == 0) {
    snprintf(line, sizeof(line), "HR MAX:%d", heartHighLimit);

  } else if (selectedSetting == 1) {
    snprintf(line, sizeof(line), "SPO2 MIN:%d", spo2LowLimit);

  } else if (selectedSetting == 2) {
    snprintf(line, sizeof(line), "RESP MAX:%d", respirationHighLimit);

  } else {
    dtostrf(temperatureHighLimit, 4, 1, valueText);

    snprintf(line, sizeof(line), "TEMP MAX:%s", valueText);
  }

  printLine(0, line);

  if (messageUntil > millis()) {
    printLine(1, "SETTINGS SAVED");
  } else {
    printLine(1, "G+ R- HoldY:Save");
  }
}

// -------- Display Manager --------
void displayPage() {
  if (settingsMode) {
    displaySettings();
    return;
  }

  if (messageUntil > millis()) {
    printLine(0, "SETTINGS SAVED");
    printLine(1, "VALUES UPDATED");
    return;
  }

  switch (currentPage) {
    case 0:
      displayHome();
      break;

    case 1:
      displayVitals();
      break;

    case 2:
      displayAlerts();
      break;

    case 3:
      displayStatistics();
      break;

    case 4:
      displayRecords();
      break;
  }
}

// -------- Button Event --------
// 0 = no event
// 1 = short press
// 2 = long press

byte buttonEvent(byte index) {
  bool reading = digitalRead(buttonPins[index]);

  if (reading != lastReading[index]) {
    lastChange[index] = millis();
    lastReading[index] = reading;
  }

  if (millis() - lastChange[index] >= DEBOUNCE_DELAY) {
    if (reading != stableState[index]) {
      stableState[index] = reading;

      if (stableState[index] == LOW) {
        pressStart[index] = millis();

      } else {
        unsigned long duration =
          millis() - pressStart[index];

        if (duration >= LONG_PRESS_TIME) {
          return 2;
        }

        return 1;
      }
    }
  }

  return 0;
}

// -------- Increase Setting --------
void increaseSetting() {
  if (selectedSetting == 0) {
    heartHighLimit += 5;
    if (heartHighLimit > 150) heartHighLimit = 150;

  } else if (selectedSetting == 1) {
    spo2LowLimit++;
    if (spo2LowLimit > 99) spo2LowLimit = 99;

  } else if (selectedSetting == 2) {
    respirationHighLimit++;
    if (respirationHighLimit > 30) respirationHighLimit = 30;

  } else {
    temperatureHighLimit += 0.5;
    if (temperatureHighLimit > 39) temperatureHighLimit = 39;
  }
}

// -------- Decrease Setting --------
void decreaseSetting() {
  if (selectedSetting == 0) {
    heartHighLimit -= 5;
    if (heartHighLimit < 50) heartHighLimit = 50;

  } else if (selectedSetting == 1) {
    spo2LowLimit--;
    if (spo2LowLimit < 90) spo2LowLimit = 90;

  } else if (selectedSetting == 2) {
    respirationHighLimit--;
    if (respirationHighLimit < 12) respirationHighLimit = 12;

  } else {
    temperatureHighLimit -= 0.5;
    if (temperatureHighLimit < 36) temperatureHighLimit = 36;
  }
}

// -------- Button Controls --------
void handleButtons() {
  byte greenEvent = buttonEvent(0);
  byte yellowEvent = buttonEvent(1);
  byte redEvent = buttonEvent(2);

  // GREEN: NEXT PAGE / INCREASE SETTING
  if (greenEvent == 1) {
    if (settingsMode) increaseSetting();
    else {
      currentPage++;
      if (currentPage >= TOTAL_PAGES) currentPage = 0;
    }
    lastDisplay = 0;
  }


  // YELLOW: SELECT / SAVE
  if (yellowEvent == 1) {
    if (settingsMode) {
      selectedSetting++;

      if (selectedSetting >= 4) {
        selectedSetting = 0;
      }
    } else {
      settingsMode = true;
      selectedSetting = 0;
    }

    lastDisplay = 0;
  }

  // YELLOW LONG PRESS: SAVE SETTINGS
  if (yellowEvent == 2 && settingsMode) {
    saveSettings();

    settingsMode = false;
    messageUntil = millis() + 1500;

    lastDisplay = 0;
  }

  // RED: decrease while editing; otherwise toggle alarm sound on any press length.
  if (redEvent == 1 || redEvent == 2) {
    if (settingsMode) {
      if (redEvent == 1) decreaseSetting();
    } else {
      alarmMuted = !alarmMuted;
      Serial.println(alarmMuted ? F("SOUND MUTED") : F("SOUND ENABLED"));
      updateAlerts();
    }
    lastDisplay = 0;
  }
}

// Local browser bridge: structured serial output, synthetic data only.
void postReading() {
  const char* status = patientStatus == 3 ? "SENSOR_ERROR" : getStatusText();
  char body[192];
  snprintf(body, sizeof(body), "{\"seq\":%lu,\"temperature_c\":%.1f,\"heart_rate\":%d,\"spo2_percent\":%d,\"respiration_bpm\":%d,\"status\":\"%s\"}", millis(), isnan(temperature) ? 0.0 : temperature, heartRate, spo2, respiration, status);
  Serial.print("VITAL_JSON:");
  Serial.println(body);
}

// -------- Setup --------
void setup() {
  Serial.begin(9600);
  EEPROM.begin(256);
  analogReadResolution(10);
  rtcReady = rtc.begin();
  pinMode(BTN_MENU, INPUT_PULLUP);
  pinMode(BTN_SELECT, INPUT_PULLUP);
  pinMode(BTN_ACK, INPUT_PULLUP);
  pinMode(LED_BLUE, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  lcd.init();
  lcd.backlight();
  loadSettings();
  dht.begin();
  digitalWrite(LED_BLUE, HIGH);
  delay(250);
  digitalWrite(LED_BLUE, LOW);

  currentPage = 0;
  settingsMode = false;
  displayPage();
  Serial.println(F("SINGLE-PATIENT MONITOR READY"));
  Serial.println(F("Green: pages | Yellow: settings | Red: mute"));
  lastRead = millis();
  lastDisplay = 0;
}

// -------- Main Loop --------
void loop() {
  handleButtons();

  if (millis() - lastRead >= READ_INTERVAL) {
    lastRead = millis();

    readSensors();
    postReading();
    lastDisplay = 0;
  }

  if (millis() - lastDisplay >= DISPLAY_INTERVAL) {
    lastDisplay = millis();

    displayPage();
  }

  normalBeep();
  delay(10);
}
