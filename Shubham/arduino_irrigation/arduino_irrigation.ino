/*
 * Smart Irrigation & Environment Monitor (Arduino Uno / Nano)
 *
 * Components & Wiring:
 *   - Soil Moisture Sensor : VCC -> 5V,  GND -> GND, AO   -> A0
 *   - DHT11 Module         : VCC -> 5V,  GND -> GND, DATA -> D2
 *   - 5V Relay Module      : VCC -> 5V,  GND -> GND, IN   -> D7
 *   - Water Motor          : External Power (+) -> Relay COM,
 *                            Relay NO -> Motor (+),
 *                            External Power (-) -> Motor (-)
 *   - Built-in Status LED  : D13 (ON when Water Motor is running)
 *
 * Serial Protocol (9600 baud):
 *   - Emits 1 JSON telemetry line every 1000 ms for the Web Dashboard
 *   - Accepts commands: AUTO, ON, OFF, TH=<5-95>, HYST=<0-20>,
 *     CALDRY, CALWET, TRIG=LOW, TRIG=HIGH, STATUS, HELP
 */

#include <EEPROM.h>
#include <DHT.h>

// ----------------- Pin Definitions ---------------------------
const uint8_t PIN_SOIL_ADC   = A0;
const uint8_t PIN_DHT11      = 2;            // D2
const uint8_t PIN_RELAY_PUMP = 7;            // D7
const uint8_t PIN_STATUS_LED = LED_BUILTIN;  // D13

// ----------------- ADC & Timing Constants --------------------
const int           ADC_MAX            = 1023;
const int16_t       DEFAULT_DRY_RAW    = 900;
const int16_t       DEFAULT_WET_RAW    = 350;
const unsigned long SAMPLE_INTERVAL_MS = 1000;
const unsigned long DHT_INTERVAL_MS    = 2500;
const unsigned long STARTUP_GUARD_MS   = 2000;

DHT dht(PIN_DHT11, DHT11);

// ----------------- Persistent EEPROM Settings ----------------
const uint8_t CFG_MAGIC = 0xA8;

struct StoredCfg {
  uint8_t magic;
  uint8_t thresh;
  uint8_t hyst;
  uint8_t actLow;
  int16_t dryRaw;
  int16_t wetRaw;
};

bool    relayActiveLow = true;   // Most 5V relay modules are Active-LOW
uint8_t thresholdPct   = 40;     // Turn Motor ON when moisture < thresholdPct
uint8_t hysteresisPct  = 5;      // Turn Motor OFF when moisture >= thresholdPct + hysteresisPct
int16_t dryRaw         = DEFAULT_DRY_RAW;
int16_t wetRaw         = DEFAULT_WET_RAW;

// ----------------- Runtime State -----------------------------
bool    autoMode        = true;
bool    pumpOn          = false;
int     lastMoistureRaw = 0;
int     lastMoisturePct = 0;
float   lastTempC       = 0.0f;
float   lastHumidity    = 0.0f;
bool    dhtOk           = false;
uint8_t dhtFailStreak   = 0;

unsigned long lastSampleMs = 0;
unsigned long lastDhtMs    = 0;

char    cmdBuf[32];
uint8_t cmdLen = 0;

// ----------------- Hardware Control --------------------------
void writeRelayPin(bool turnOn) {
  uint8_t level = relayActiveLow ? (turnOn ? LOW : HIGH) : (turnOn ? HIGH : LOW);
  digitalWrite(PIN_RELAY_PUMP, level);
}

void applyPumpOutput(bool turnOn) {
  pumpOn = turnOn;
  writeRelayPin(turnOn);
  digitalWrite(PIN_STATUS_LED, turnOn ? HIGH : LOW);
}

// ----------------- EEPROM Persistence ------------------------
void loadSettings() {
  StoredCfg cfg;
  EEPROM.get(0, cfg);
  if (cfg.magic == CFG_MAGIC) {
    thresholdPct   = cfg.thresh;
    hysteresisPct  = cfg.hyst;
    relayActiveLow = (cfg.actLow != 0);
    dryRaw         = cfg.dryRaw;
    wetRaw         = cfg.wetRaw;
  }

  if (thresholdPct < 5 || thresholdPct > 95) thresholdPct = 40;
  if (hysteresisPct > 20) hysteresisPct = 5;
  if (dryRaw < 0 || dryRaw > ADC_MAX || wetRaw < 0 || wetRaw > ADC_MAX || dryRaw == wetRaw) {
    dryRaw = DEFAULT_DRY_RAW;
    wetRaw = DEFAULT_WET_RAW;
  }
}

void saveSettings() {
  StoredCfg cfg;
  cfg.magic  = CFG_MAGIC;
  cfg.thresh = thresholdPct;
  cfg.hyst   = hysteresisPct;
  cfg.actLow = relayActiveLow ? 1 : 0;
  cfg.dryRaw = dryRaw;
  cfg.wetRaw = wetRaw;
  EEPROM.put(0, cfg);
}

// ----------------- Sensor Reading ----------------------------
int readSoilAdcTrimmed() {
  const uint8_t N = 12;
  int sum  = 0;
  int minV = ADC_MAX;
  int maxV = 0;

  for (uint8_t i = 0; i < N; i++) {
    int v = analogRead(PIN_SOIL_ADC);
    sum += v;
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
    delay(2);
  }
  return (sum - minV - maxV) / (N - 2);
}

int computeMoisturePct(int raw) {
  long pct = map((long)raw, (long)dryRaw, (long)wetRaw, 0L, 100L);
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return (int)pct;
}

void updateSensors(bool forceDht) {
  lastMoistureRaw = readSoilAdcTrimmed();
  lastMoisturePct = computeMoisturePct(lastMoistureRaw);

  unsigned long now = millis();
  if (forceDht || (now - lastDhtMs >= DHT_INTERVAL_MS)) {
    lastDhtMs = now;
    float h = dht.readHumidity();
    float t = dht.readTemperature();
    if (!isnan(h) && !isnan(t) && h >= 0.0f && h <= 100.0f) {
      lastHumidity  = h;
      lastTempC     = t;
      dhtOk         = true;
      dhtFailStreak = 0;
    } else {
      if (dhtFailStreak < 10) dhtFailStreak++;
      if (dhtFailStreak >= 3) {
        dhtOk = false;
      }
    }
  }
}

void updateAutoControl() {
  if (!autoMode || millis() < STARTUP_GUARD_MS) {
    return;
  }

  int cutoff = (int)thresholdPct + (int)hysteresisPct;
  if (cutoff > 100) cutoff = 100;

  if (!pumpOn && lastMoisturePct < (int)thresholdPct) {
    applyPumpOutput(true);
    Serial.print(F("{\"event\":\"Auto: Moisture "));
    Serial.print(lastMoisturePct);
    Serial.print(F("% < "));
    Serial.print(thresholdPct);
    Serial.println(F("% -> Motor ON\",\"level\":\"ok\"}"));
  } else if (pumpOn && lastMoisturePct >= cutoff) {
    applyPumpOutput(false);
    Serial.print(F("{\"event\":\"Auto: Moisture "));
    Serial.print(lastMoisturePct);
    Serial.print(F("% >= "));
    Serial.print(cutoff);
    Serial.println(F("% -> Motor OFF\",\"level\":\"info\"}"));
  }
}

// ----------------- JSON Telemetry & Commands -----------------
void printJsonState() {
  Serial.print(F("{\"board\":\"Arduino\",\"adcMax\":"));
  Serial.print(ADC_MAX);
  Serial.print(F(",\"moisture\":"));
  Serial.print(lastMoisturePct);
  Serial.print(F(",\"moistureRaw\":"));
  Serial.print(lastMoistureRaw);
  Serial.print(F(",\"temp\":"));
  Serial.print(lastTempC, 1);
  Serial.print(F(",\"humidity\":"));
  Serial.print(lastHumidity, 1);
  Serial.print(F(",\"dhtOk\":"));
  Serial.print(dhtOk ? F("true") : F("false"));
  Serial.print(F(",\"pump\":"));
  Serial.print(pumpOn ? F("true") : F("false"));
  Serial.print(F(",\"mode\":\""));
  Serial.print(autoMode ? F("auto") : F("manual"));
  Serial.print(F("\",\"threshold\":"));
  Serial.print(thresholdPct);
  Serial.print(F(",\"hysteresis\":"));
  Serial.print(hysteresisPct);
  Serial.print(F(",\"dryRaw\":"));
  Serial.print(dryRaw);
  Serial.print(F(",\"wetRaw\":"));
  Serial.print(wetRaw);
  Serial.print(F(",\"activeLow\":"));
  Serial.print(relayActiveLow ? F("true") : F("false"));
  Serial.println(F("}"));
}

void printEventJson(const __FlashStringHelper* msg, const __FlashStringHelper* lvl) {
  Serial.print(F("{\"event\":\""));
  Serial.print(msg);
  Serial.print(F("\",\"level\":\""));
  Serial.print(lvl);
  Serial.println(F("\"}"));
}

void handleCommand(char* cmd) {
  for (uint8_t i = 0; cmd[i]; i++) {
    if (cmd[i] >= 'a' && cmd[i] <= 'z') {
      cmd[i] -= ('a' - 'A');
    }
  }

  if (strcmp(cmd, "AUTO") == 0) {
    autoMode = true;
    printEventJson(F("Switched to AUTO mode"), F("info"));
    updateAutoControl();
    printJsonState();
  } else if (strcmp(cmd, "ON") == 0) {
    autoMode = false;
    applyPumpOutput(true);
    printEventJson(F("Manual: Water Motor ON"), F("ok"));
    printJsonState();
  } else if (strcmp(cmd, "OFF") == 0) {
    autoMode = false;
    applyPumpOutput(false);
    printEventJson(F("Manual: Water Motor OFF"), F("info"));
    printJsonState();
  } else if (strncmp(cmd, "TH=", 3) == 0) {
    int val = atoi(cmd + 3);
    if (val >= 5 && val <= 95) {
      thresholdPct = (uint8_t)val;
      saveSettings();
      printEventJson(F("Threshold saved to EEPROM"), F("ok"));
      printJsonState();
    } else {
      printEventJson(F("Invalid TH (must be 5-95)"), F("warn"));
    }
  } else if (strncmp(cmd, "HYST=", 5) == 0) {
    int val = atoi(cmd + 5);
    if (val >= 0 && val <= 20) {
      hysteresisPct = (uint8_t)val;
      saveSettings();
      printEventJson(F("Hysteresis saved to EEPROM"), F("ok"));
      printJsonState();
    } else {
      printEventJson(F("Invalid HYST (must be 0-20)"), F("warn"));
    }
  } else if (strcmp(cmd, "CALDRY") == 0) {
    dryRaw = lastMoistureRaw;
    if (dryRaw == wetRaw) dryRaw = min(ADC_MAX, dryRaw + 10);
    saveSettings();
    lastMoisturePct = computeMoisturePct(lastMoistureRaw);
    printEventJson(F("Dry calibration saved to EEPROM"), F("ok"));
    printJsonState();
  } else if (strcmp(cmd, "CALWET") == 0) {
    wetRaw = lastMoistureRaw;
    if (wetRaw == dryRaw) wetRaw = max(0, wetRaw - 10);
    saveSettings();
    lastMoisturePct = computeMoisturePct(lastMoistureRaw);
    printEventJson(F("Wet calibration saved to EEPROM"), F("ok"));
    printJsonState();
  } else if (strcmp(cmd, "TRIG=LOW") == 0) {
    relayActiveLow = true;
    saveSettings();
    applyPumpOutput(pumpOn);
    printEventJson(F("Relay trigger: Active-LOW saved"), F("ok"));
    printJsonState();
  } else if (strcmp(cmd, "TRIG=HIGH") == 0) {
    relayActiveLow = false;
    saveSettings();
    applyPumpOutput(pumpOn);
    printEventJson(F("Relay trigger: Active-HIGH saved"), F("ok"));
    printJsonState();
  } else if (strcmp(cmd, "STATUS") == 0) {
    printJsonState();
  } else if (strcmp(cmd, "HELP") == 0) {
    printEventJson(F("Commands: AUTO, ON, OFF, TH=<5-95>, HYST=<0-20>, CALDRY, CALWET, TRIG=LOW|HIGH, STATUS"), F("info"));
  } else if (cmd[0] != '\0') {
    printEventJson(F("Unknown command (send HELP)"), F("warn"));
  }
}

void pollSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r' || c == '\n') {
      if (cmdLen > 0) {
        cmdBuf[cmdLen] = '\0';
        handleCommand(cmdBuf);
        cmdLen = 0;
      }
    } else if (cmdLen < sizeof(cmdBuf) - 1) {
      cmdBuf[cmdLen++] = c;
    }
  }
}

// ----------------- Setup & Loop ------------------------------
void setup() {
  Serial.begin(9600);
  loadSettings();

  pinMode(PIN_RELAY_PUMP, OUTPUT);
  pinMode(PIN_STATUS_LED, OUTPUT);
  applyPumpOutput(false);

  dht.begin();
  delay(1200);  // DHT11 needs >= 1s after power-up before first read
  updateSensors(true);

  printEventJson(F("Arduino Smart Irrigation Ready"), F("ok"));
  printJsonState();
}

void loop() {
  pollSerial();

  unsigned long now = millis();
  if (now - lastSampleMs >= SAMPLE_INTERVAL_MS) {
    lastSampleMs = now;
    updateSensors(false);
    updateAutoControl();
    printJsonState();
  }
}
