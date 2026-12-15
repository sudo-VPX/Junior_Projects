/*
 * Smart Irrigation & Environment Monitor (ESP8266 / ESP32 Standalone AP + Captive Portal)
 *
 * Wi-Fi Access Point:
 *   SSID     : _ESP_
 *   Password : ESP_123_ab
 *   IP       : 192.168.4.1
 *   DNS Port : 53 (Captive Portal auto-opens Web GUI on connect)
 *
 * Pinout (ESP8266 NodeMCU / D1 Mini):
 *   - Soil Moisture Sensor AO -> A0
 *   - DHT11 Module DATA       -> D2 (GPIO 4)
 *   - Dual Relay CH1 (IN1)    -> D5 (GPIO 14) -> Water Motor Pump
 *   - Dual Relay CH2 (IN2)    -> D6 (GPIO 12) -> Aux / Spare Channel
 *   - Built-in Status LED     -> GPIO 2 (Active LOW)
 *
 * Pinout (ESP32 DevKit):
 *   - Soil Moisture Sensor AO -> GPIO 34 (ADC1)
 *   - DHT11 Module DATA       -> GPIO 27
 *   - Dual Relay CH1 (IN1)    -> GPIO 26 -> Water Motor Pump
 *   - Dual Relay CH2 (IN2)    -> GPIO 25 -> Aux / Spare Channel
 *   - Built-in Status LED     -> GPIO 2  (Active HIGH)
 */

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266WebServer.h>
  #include <EEPROM.h>
  using WebServerType = ESP8266WebServer;
#elif defined(ESP32)
  #include <WiFi.h>
  #include <WebServer.h>
  #include <Preferences.h>
  using WebServerType = WebServer;
#else
  #error "This firmware targets ESP8266 or ESP32."
#endif

#include <DNSServer.h>
#include <DHT.h>
#include "web_ui.h"

// ----------------- Wi-Fi AP & Captive Portal -----------------
const char* AP_SSID  = "_ESP_";
const char* AP_PASS  = "ESP_123_ab";
const byte  DNS_PORT = 53;
IPAddress AP_IP(192, 168, 4, 1);
IPAddress AP_NETMASK(255, 255, 255, 0);

DNSServer dnsServer;
WebServerType server(80);

// ----------------- Board-Specific Pins & Config --------------
#if defined(ESP8266)
  const char*   BOARD_NAME      = "ESP8266";
  const int     ADC_MAX         = 1023;
  const int16_t DEFAULT_DRY_RAW = 880;
  const int16_t DEFAULT_WET_RAW = 360;

  const uint8_t PIN_SOIL_ADC    = A0;
  const uint8_t PIN_DHT11       = 4;   // D2
  const uint8_t PIN_RELAY_PUMP  = 14;  // D5
  const uint8_t PIN_RELAY_AUX   = 12;  // D6
  const uint8_t PIN_STATUS_LED  = LED_BUILTIN;
  const bool    LED_ACTIVE_LOW  = true;

  struct StoredCfg {
    uint8_t magic;
    uint8_t thresh;
    uint8_t hyst;
    uint8_t actLow;
    int16_t dryRaw;
    int16_t wetRaw;
  };
  const uint8_t CFG_MAGIC = 0xA7;
#else
  const char*   BOARD_NAME      = "ESP32";
  const int     ADC_MAX         = 4095;
  const int16_t DEFAULT_DRY_RAW = 3200;
  const int16_t DEFAULT_WET_RAW = 1350;

  const uint8_t PIN_SOIL_ADC    = 34;  // ADC1_CH6 (safe with Wi-Fi)
  const uint8_t PIN_DHT11       = 27;
  const uint8_t PIN_RELAY_PUMP  = 26;
  const uint8_t PIN_RELAY_AUX   = 25;
  const uint8_t PIN_STATUS_LED  = 2;
  const bool    LED_ACTIVE_LOW  = false;

  Preferences prefs;
#endif

// ----------------- Timing & Control --------------------------
const unsigned long SAMPLE_INTERVAL_MS = 1000;
const unsigned long DHT_INTERVAL_MS    = 2500;
const unsigned long STARTUP_GUARD_MS   = 2000;

DHT dht(PIN_DHT11, DHT11);

// ----------------- Persistent Settings -----------------------
bool     relayActiveLow = true;   // SRD-05VDC-SL-C modules are normally Active-LOW
uint8_t  thresholdPct   = 40;     // Turn Motor ON when moisture < thresholdPct
uint8_t  hysteresisPct  = 5;      // Turn Motor OFF when moisture >= thresholdPct + hysteresisPct
int16_t  dryRaw         = DEFAULT_DRY_RAW;
int16_t  wetRaw         = DEFAULT_WET_RAW;

// ----------------- Runtime State -----------------------------
bool     autoMode        = true;
bool     pumpOn          = false;
bool     auxOn           = false;

int      lastMoistureRaw = 0;
int      lastMoisturePct = 0;
float    lastTempC       = 0.0f;
float    lastHumidity    = 0.0f;
bool     dhtOk           = false;
uint8_t  dhtFailStreak   = 0;

unsigned long lastSampleMs = 0;
unsigned long lastDhtMs    = 0;

// ----------------- History Ring Buffer -----------------------
const uint8_t MAX_HISTORY = 60;
struct HistoryPoint {
  uint8_t m;
  float   t;
  float   h;
  uint8_t p;
};
HistoryPoint historyBuf[MAX_HISTORY];
uint8_t historyCount = 0;
uint8_t historyHead  = 0;

// ----------------- Activity Log Ring Buffer ------------------
const uint8_t MAX_EVENTS = 16;
struct EventEntry {
  uint32_t tSec;
  String   lvl;
  String   msg;
};
EventEntry eventBuf[MAX_EVENTS];
uint8_t eventCount = 0;
uint8_t eventHead  = 0;

void addEvent(const String& msg, const String& lvl = "") {
  eventBuf[eventHead] = { (uint32_t)(millis() / 1000UL), lvl, msg };
  eventHead = (eventHead + 1) % MAX_EVENTS;
  if (eventCount < MAX_EVENTS) eventCount++;
}

void pushHistory(uint8_t m, float t, float h, bool p) {
  historyBuf[historyHead] = { m, t, h, (uint8_t)(p ? 1 : 0) };
  historyHead = (historyHead + 1) % MAX_HISTORY;
  if (historyCount < MAX_HISTORY) historyCount++;
}

// ----------------- Hardware Control --------------------------
void writeRelayPin(uint8_t pin, bool turnOn) {
  uint8_t level = relayActiveLow ? (turnOn ? LOW : HIGH) : (turnOn ? HIGH : LOW);
  digitalWrite(pin, level);
}

void writeStatusLed(bool on) {
  uint8_t level = LED_ACTIVE_LOW ? (on ? LOW : HIGH) : (on ? HIGH : LOW);
  digitalWrite(PIN_STATUS_LED, level);
}

void applyPumpOutput(bool turnOn) {
  pumpOn = turnOn;
  writeRelayPin(PIN_RELAY_PUMP, turnOn);
  writeStatusLed(turnOn);
}

void applyAuxOutput(bool turnOn) {
  auxOn = turnOn;
  writeRelayPin(PIN_RELAY_AUX, turnOn);
}

void loadSettings() {
#if defined(ESP8266)
  EEPROM.begin(64);
  StoredCfg cfg;
  EEPROM.get(0, cfg);
  if (cfg.magic == CFG_MAGIC) {
    thresholdPct   = cfg.thresh;
    hysteresisPct  = cfg.hyst;
    relayActiveLow = (cfg.actLow != 0);
    dryRaw         = cfg.dryRaw;
    wetRaw         = cfg.wetRaw;
  }
#else
  prefs.begin("irrigation", true);
  thresholdPct   = prefs.getUChar("thresh", 40);
  hysteresisPct  = prefs.getUChar("hyst", 5);
  relayActiveLow = prefs.getBool("actLow", true);
  dryRaw         = prefs.getShort("dryRaw", DEFAULT_DRY_RAW);
  wetRaw         = prefs.getShort("wetRaw", DEFAULT_WET_RAW);
  prefs.end();
#endif

  if (thresholdPct < 5 || thresholdPct > 95) thresholdPct = 40;
  if (hysteresisPct > 20) hysteresisPct = 5;
  if (dryRaw < 0 || dryRaw > ADC_MAX || wetRaw < 0 || wetRaw > ADC_MAX || dryRaw == wetRaw) {
    dryRaw = DEFAULT_DRY_RAW;
    wetRaw = DEFAULT_WET_RAW;
  }
}

void saveSettings() {
#if defined(ESP8266)
  StoredCfg cfg;
  cfg.magic  = CFG_MAGIC;
  cfg.thresh = thresholdPct;
  cfg.hyst   = hysteresisPct;
  cfg.actLow = relayActiveLow ? 1 : 0;
  cfg.dryRaw = dryRaw;
  cfg.wetRaw = wetRaw;
  EEPROM.put(0, cfg);
  EEPROM.commit();
#else
  prefs.begin("irrigation", false);
  prefs.putUChar("thresh", thresholdPct);
  prefs.putUChar("hyst", hysteresisPct);
  prefs.putBool("actLow", relayActiveLow);
  prefs.putShort("dryRaw", dryRaw);
  prefs.putShort("wetRaw", wetRaw);
  prefs.end();
#endif
}

// ----------------- Sensor Reading ----------------------------
int readSoilAdcTrimmed() {
  const uint8_t N = 12;
  int sum = 0;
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
    addEvent("Auto: Moisture " + String(lastMoisturePct) + "% < " + String(thresholdPct) + "% -> Motor ON", "ok");
  } else if (pumpOn && lastMoisturePct >= cutoff) {
    applyPumpOutput(false);
    addEvent("Auto: Moisture " + String(lastMoisturePct) + "% >= " + String(cutoff) + "% -> Motor OFF", "");
  }
}

// ----------------- JSON Builder ------------------------------
String jsonEscape(const String& s) {
  String out;
  out.reserve(s.length() + 4);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"') out += "\\\"";
    else if (c == '\\') out += "\\\\";
    else out += c;
  }
  return out;
}

void sendStateJson() {
  String json;
  json.reserve(3000);

  json += "{\"board\":\"";        json += BOARD_NAME;
  json += "\",\"adcMax\":";       json += ADC_MAX;
  json += ",\"moisture\":";       json += lastMoisturePct;
  json += ",\"moistureRaw\":";    json += lastMoistureRaw;
  json += ",\"temp\":";           json += String(lastTempC, 1);
  json += ",\"humidity\":";       json += String(lastHumidity, 1);
  json += ",\"dhtOk\":";          json += (dhtOk ? "true" : "false");
  json += ",\"pump\":";           json += (pumpOn ? "true" : "false");
  json += ",\"aux\":";            json += (auxOn ? "true" : "false");
  json += ",\"mode\":\"";         json += (autoMode ? "auto" : "manual");
  json += "\",\"threshold\":";    json += thresholdPct;
  json += ",\"hysteresis\":";     json += hysteresisPct;
  json += ",\"relayActiveLow\":"; json += (relayActiveLow ? 1 : 0);
  json += ",\"dryRaw\":";         json += dryRaw;
  json += ",\"wetRaw\":";         json += wetRaw;
  json += ",\"uptime\":";         json += (millis() / 1000UL);
  json += ",\"clients\":";        json += WiFi.softAPgetStationNum();

  json += ",\"history\":[";
  uint8_t startIdx = (historyCount == MAX_HISTORY) ? historyHead : 0;
  for (uint8_t i = 0; i < historyCount; i++) {
    uint8_t idx = (startIdx + i) % MAX_HISTORY;
    if (i > 0) json += ",";
    json += "{\"m\":";  json += historyBuf[idx].m;
    json += ",\"t\":";  json += String(historyBuf[idx].t, 1);
    json += ",\"h\":";  json += String(historyBuf[idx].h, 1);
    json += ",\"p\":";  json += historyBuf[idx].p;
    json += "}";
  }
  json += "]";

  json += ",\"events\":[";
  for (uint8_t i = 0; i < eventCount; i++) {
    uint8_t idx = (eventHead + MAX_EVENTS - 1 - i) % MAX_EVENTS;
    if (i > 0) json += ",";
    json += "{\"t\":";     json += eventBuf[idx].tSec;
    json += ",\"lvl\":\""; json += jsonEscape(eventBuf[idx].lvl);
    json += "\",\"msg\":\""; json += jsonEscape(eventBuf[idx].msg);
    json += "\"}";
  }
  json += "]}";

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

// ----------------- HTTP & Captive Portal Handlers ------------
bool isApIpHost(const String& host) {
  return host.startsWith("192.168.4.1");
}

void sendNoCacheHeaders() {
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.sendHeader("Pragma", "no-cache");
  server.sendHeader("Expires", "-1");
}

void handleRoot() {
  if (!isApIpHost(server.hostHeader())) {
    sendNoCacheHeaders();
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, "text/plain", "");
    return;
  }
  sendNoCacheHeaders();
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleCaptiveRedirect() {
  sendNoCacheHeaders();
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "Redirecting to Smart Irrigation Web GUI...");
}

void handleApiMode() {
  String m = server.arg("mode");
  if (m.equalsIgnoreCase("auto")) {
    autoMode = true;
    addEvent("Switched to AUTO rule mode", "");
    updateAutoControl();
  } else if (m.equalsIgnoreCase("manual")) {
    autoMode = false;
    addEvent("Switched to MANUAL mode", "");
  }
  sendStateJson();
}

void handleApiPump() {
  String st = server.arg("state");
  autoMode = false;
  if (st.equalsIgnoreCase("on")) {
    applyPumpOutput(true);
    addEvent("Manual: Water Motor turned ON", "ok");
  } else if (st.equalsIgnoreCase("off")) {
    applyPumpOutput(false);
    addEvent("Manual: Water Motor turned OFF", "");
  }
  sendStateJson();
}

void handleApiAux() {
  String st = server.arg("state");
  bool turnOn = st.equalsIgnoreCase("on");
  applyAuxOutput(turnOn);
  addEvent(String("Relay CH2 (Aux) turned ") + (turnOn ? "ON" : "OFF"), "");
  sendStateJson();
}

void handleApiSettings() {
  bool changed = false;

  if (server.hasArg("threshold")) {
    int v = server.arg("threshold").toInt();
    if (v >= 5 && v <= 95) {
      thresholdPct = (uint8_t)v;
      changed = true;
    }
  }
  if (server.hasArg("hysteresis")) {
    int h = server.arg("hysteresis").toInt();
    if (h >= 0 && h <= 20) {
      hysteresisPct = (uint8_t)h;
      changed = true;
    }
  }
  if (server.hasArg("relayActiveLow")) {
    relayActiveLow = (server.arg("relayActiveLow").toInt() != 0);
    applyPumpOutput(pumpOn);
    applyAuxOutput(auxOn);
    changed = true;
  }
  if (server.hasArg("dryRaw") && server.hasArg("wetRaw")) {
    int d = server.arg("dryRaw").toInt();
    int w = server.arg("wetRaw").toInt();
    if (d >= 0 && d <= ADC_MAX && w >= 0 && w <= ADC_MAX && d != w) {
      dryRaw = (int16_t)d;
      wetRaw = (int16_t)w;
      lastMoisturePct = computeMoisturePct(lastMoistureRaw);
      changed = true;
    }
  }

  if (changed) {
    saveSettings();
    updateAutoControl();
    addEvent("Settings saved (Threshold < " + String(thresholdPct) + "%)", "ok");
  }
  sendStateJson();
}

void setupWebServer() {
  server.on("/", HTTP_GET, handleRoot);

  // Captive portal probe URLs (Android, iOS, macOS, Windows)
  server.on("/generate_204", HTTP_GET, handleCaptiveRedirect);
  server.on("/gen_204", HTTP_GET, handleCaptiveRedirect);
  server.on("/hotspot-detect.html", HTTP_GET, handleCaptiveRedirect);
  server.on("/library/test/success.html", HTTP_GET, handleCaptiveRedirect);
  server.on("/ncsi.txt", HTTP_GET, handleCaptiveRedirect);
  server.on("/connecttest.txt", HTTP_GET, handleCaptiveRedirect);
  server.on("/fwlink", HTTP_GET, handleCaptiveRedirect);
  server.on("/redirect", HTTP_GET, handleCaptiveRedirect);
  server.on("/canonical.html", HTTP_GET, handleCaptiveRedirect);
  server.on("/success.txt", HTTP_GET, handleCaptiveRedirect);

  server.on("/api/state", HTTP_GET, sendStateJson);
  server.on("/api/mode", HTTP_POST, handleApiMode);
  server.on("/api/pump", HTTP_POST, handleApiPump);
  server.on("/api/aux", HTTP_POST, handleApiAux);
  server.on("/api/settings", HTTP_POST, handleApiSettings);

  server.onNotFound([]() {
    if (!isApIpHost(server.hostHeader())) {
      handleCaptiveRedirect();
    } else {
      handleRoot();
    }
  });

  server.begin();
}

// ----------------- Setup & Loop ------------------------------
void setup() {
  loadSettings();

  // Pre-load OFF level before OUTPUT so relay never clicks on boot
  writeRelayPin(PIN_RELAY_PUMP, false);
  writeRelayPin(PIN_RELAY_AUX, false);
  pinMode(PIN_RELAY_PUMP, OUTPUT);
  pinMode(PIN_RELAY_AUX, OUTPUT);
  pinMode(PIN_STATUS_LED, OUTPUT);
  applyPumpOutput(false);
  applyAuxOutput(false);

  Serial.begin(115200);
#if defined(ESP32)
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_SOIL_ADC, ADC_11db);
#endif

  dht.begin();

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_IP, AP_NETMASK);
  WiFi.softAP(AP_SSID, AP_PASS);
  delay(100);

  // DNS Captive Portal on Port 53 -> resolves all domains to 192.168.4.1
  dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer.start(DNS_PORT, "*", AP_IP);

  setupWebServer();

  addEvent(String(BOARD_NAME) + " AP '_ESP_' ready on 192.168.4.1", "ok");
  updateSensors(true);
  pushHistory((uint8_t)lastMoisturePct, lastTempC, lastHumidity, pumpOn);

  Serial.println();
  Serial.println("=== Smart Irrigation Ready ===");
  Serial.print("Board      : "); Serial.println(BOARD_NAME);
  Serial.print("Wi-Fi SSID : "); Serial.println(AP_SSID);
  Serial.print("AP IP      : "); Serial.println(WiFi.softAPIP());
  Serial.println("DNS Portal : Port 53 active");
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();

  unsigned long now = millis();
  if (now - lastSampleMs >= SAMPLE_INTERVAL_MS) {
    lastSampleMs = now;
    updateSensors(false);
    updateAutoControl();
    pushHistory((uint8_t)lastMoisturePct, lastTempC, lastHumidity, pumpOn);
  }
}
