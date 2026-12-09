/*
 * Smart Soil Moisture & Plant Monitoring System (Arduino UNO)
 * Sensors & Actuators:
 *   - Soil Moisture Sensor (Analog Out -> A0)
 *   - DHT11 Temp/Humidity Sensor (DATA -> D2)
 *   - Mini DC Motor Pump via Relay or Transistor Driver (Control -> D7)
 *
 * Serial Protocol (9600 baud, newline-terminated):
 *   Out: {"moisture":62,"moistureRaw":548,"temp":26.0,"humidity":58.0,"dhtOk":true,"pump":false,"mode":"auto","threshold":35,"dryRaw":950,"wetRaw":320,"uptime":42}
 *   In : MODE:AUTO | MODE:MANUAL | PUMP:ON | PUMP:OFF | THRESH:<0-100> | CAL:<dry>,<wet> | STATUS
 */

#include <EEPROM.h>
#include "dht11.h"

// ----------------- Pin Configuration -----------------
const uint8_t PIN_SOIL_ANALOG = A0;
const uint8_t PIN_DHT11       = 2;
const uint8_t PIN_PUMP_CTRL   = 7;
const uint8_t PIN_STATUS_LED  = LED_BUILTIN;

// Set to false if using an Active-LOW 5V relay module (where LOW turns pump ON).
// Set to true for Active-HIGH relays, MOSFETs, or NPN transistors (2N2222/TIP122).
const bool PUMP_ACTIVE_HIGH = true;

// ----------------- Timing & Control ------------------
const unsigned long TELEMETRY_INTERVAL_MS = 1000;
const unsigned long DHT_INTERVAL_MS       = 2000;
const unsigned long STARTUP_GUARD_MS      = 2000;
const uint8_t HYSTERESIS_PCT              = 5;

// ----------------- EEPROM Persistence ----------------
const uint8_t EEPROM_MAGIC = 0x5A;
struct StoredConfig {
  uint8_t magic;
  uint8_t thresholdPct;
  int16_t dryRaw;
  int16_t wetRaw;
};

// ----------------- Runtime State ---------------------
DHT11Sensor dht(PIN_DHT11);

bool autoMode       = true;
bool pumpOn         = false;
uint8_t thresholdPct = 35;
int16_t dryRaw      = 950;
int16_t wetRaw      = 320;

int lastMoistureRaw = 0;
int lastMoisturePct = 0;
float lastTempC     = 0.0f;
float lastHumidity  = 0.0f;
bool dhtOk          = false;

unsigned long lastTelemetryMs = 0;
unsigned long lastDhtMs       = 0;
String serialBuffer           = "";

void applyPumpOutput(bool turnOn) {
  pumpOn = turnOn;
  uint8_t level = PUMP_ACTIVE_HIGH ? (turnOn ? HIGH : LOW) : (turnOn ? LOW : HIGH);
  digitalWrite(PIN_PUMP_CTRL, level);
  digitalWrite(PIN_STATUS_LED, turnOn ? HIGH : LOW);
}

void saveConfig() {
  StoredConfig cfg;
  cfg.magic        = EEPROM_MAGIC;
  cfg.thresholdPct = thresholdPct;
  cfg.dryRaw       = dryRaw;
  cfg.wetRaw       = wetRaw;
  EEPROM.put(0, cfg);
}

void loadConfig() {
  StoredConfig cfg;
  EEPROM.get(0, cfg);
  if (cfg.magic == EEPROM_MAGIC &&
      cfg.thresholdPct <= 100 &&
      cfg.dryRaw >= 0 && cfg.dryRaw <= 1023 &&
      cfg.wetRaw >= 0 && cfg.wetRaw <= 1023 &&
      cfg.dryRaw != cfg.wetRaw) {
    thresholdPct = cfg.thresholdPct;
    dryRaw       = cfg.dryRaw;
    wetRaw       = cfg.wetRaw;
  }
}

int readSoilMoistureAveraged() {
  long sum = 0;
  const uint8_t samples = 8;
  for (uint8_t i = 0; i < samples; i++) {
    sum += analogRead(PIN_SOIL_ANALOG);
    delay(2);
  }
  return (int)(sum / samples);
}

int computeMoisturePercent(int raw) {
  long pct = map((long)raw, (long)dryRaw, (long)wetRaw, 0L, 100L);
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return (int)pct;
}

void updateSensors(bool forceDht) {
  lastMoistureRaw = readSoilMoistureAveraged();
  lastMoisturePct = computeMoisturePercent(lastMoistureRaw);

  unsigned long now = millis();
  if (forceDht || (now - lastDhtMs >= DHT_INTERVAL_MS)) {
    lastDhtMs = now;
    float t = 0.0f;
    float h = 0.0f;
    if (dht.read(t, h)) {
      lastTempC    = t;
      lastHumidity = h;
      dhtOk        = true;
    } else {
      dhtOk = false;
    }
  }
}

void updateAutoControl() {
  if (!autoMode || millis() < STARTUP_GUARD_MS) {
    return;
  }

  if (!pumpOn && lastMoisturePct < (int)thresholdPct) {
    applyPumpOutput(true);
  } else if (pumpOn && lastMoisturePct >= (int)thresholdPct + HYSTERESIS_PCT) {
    applyPumpOutput(false);
  }
}

void sendTelemetry() {
  Serial.print(F("{\"moisture\":"));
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
  Serial.print(F(",\"dryRaw\":"));
  Serial.print(dryRaw);
  Serial.print(F(",\"wetRaw\":"));
  Serial.print(wetRaw);
  Serial.print(F(",\"uptime\":"));
  Serial.print(millis() / 1000UL);
  Serial.println(F("}"));
}

void handleCommand(String cmd) {
  cmd.trim();
  if (cmd.length() == 0) return;

  if (cmd.equalsIgnoreCase("MODE:AUTO")) {
    autoMode = true;
    updateAutoControl();
  } else if (cmd.equalsIgnoreCase("MODE:MANUAL")) {
    autoMode = false;
  } else if (cmd.equalsIgnoreCase("PUMP:ON")) {
    autoMode = false;
    applyPumpOutput(true);
  } else if (cmd.equalsIgnoreCase("PUMP:OFF")) {
    autoMode = false;
    applyPumpOutput(false);
  } else if (cmd.startsWith("THRESH:") || cmd.startsWith("thresh:")) {
    int val = cmd.substring(7).toInt();
    if (val >= 0 && val <= 100) {
      thresholdPct = (uint8_t)val;
      saveConfig();
      updateAutoControl();
    }
  } else if (cmd.startsWith("CAL:") || cmd.startsWith("cal:")) {
    int commaIdx = cmd.indexOf(',', 4);
    if (commaIdx > 4) {
      int newDry = cmd.substring(4, commaIdx).toInt();
      int newWet = cmd.substring(commaIdx + 1).toInt();
      if (newDry >= 0 && newDry <= 1023 && newWet >= 0 && newWet <= 1023 && newDry != newWet) {
        dryRaw = (int16_t)newDry;
        wetRaw = (int16_t)newWet;
        saveConfig();
        lastMoisturePct = computeMoisturePercent(lastMoistureRaw);
        updateAutoControl();
      }
    }
  } else if (cmd.equalsIgnoreCase("STATUS")) {
    updateSensors(false);
  }

  sendTelemetry();
}

void readSerialCommands() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (serialBuffer.length() > 0) {
        handleCommand(serialBuffer);
        serialBuffer = "";
      }
    } else if (serialBuffer.length() < 64) {
      serialBuffer += c;
    }
  }
}

void setup() {
  pinMode(PIN_PUMP_CTRL, OUTPUT);
  pinMode(PIN_STATUS_LED, OUTPUT);
  applyPumpOutput(false);

  Serial.begin(9600);
  dht.begin();
  loadConfig();

  delay(500);
  updateSensors(true);
  sendTelemetry();
}

void loop() {
  readSerialCommands();

  unsigned long now = millis();
  if (now - lastTelemetryMs >= TELEMETRY_INTERVAL_MS) {
    lastTelemetryMs = now;
    updateSensors(false);
    updateAutoControl();
    sendTelemetry();
  }
}
