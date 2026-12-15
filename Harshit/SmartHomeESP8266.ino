#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <DNSServer.h>
#include <DHT.h>
#include "web_assets.h"

// ========================
// Pin Definitions (Unchanged)
// ========================
#define DHT_PIN     D2    // GPIO4  - DHT11 Data
#define DHT_TYPE    DHT11
#define LDR_PIN     A0    // ADC0   - LDR Module Analog Out (AO)
#define PIR_PIN     D5    // GPIO14 - BS312 PIR Motion Sensor OUT
#define RELAY_PIN   D1    // GPIO5  - 5V Relay Module IN (Controls 12V Fan)
#define BLUE_LED    D6    // GPIO12 - Blue LED (+ 1K Resistor)
#define YELLOW_LED  D7    // GPIO13 - Yellow LED (+ 1K Resistor)
#define BUZZER_PIN  D8    // GPIO15 - Small Buzzer

// Most 5V relay modules (SLA-5VDC-SL-C) are Active-LOW.
#define RELAY_ON    LOW
#define RELAY_OFF   HIGH

// Hotspot Credentials
const char* AP_SSID = "ESP";
const char* AP_PASS = "ESP123ab";

const byte DNS_PORT = 53;
IPAddress apIP(192, 168, 4, 1);

DHT dht(DHT_PIN, DHT_TYPE);
ESP8266WebServer server(80);
DNSServer dnsServer;

// ========================
// System & Automation State
// ========================
bool fanState = false;
bool blueLedState = false;
bool yellowLedState = false;
bool buzzerManual = false;
bool buzzerActive = false;

bool autoTemp = true;     // Temp >= tempThresh -> Fan ON | Temp < tempThresh -> Yellow LED ON
bool autoLight = true;    // Dark (< lightThresh) -> Both Blue & Yellow LEDs ON
bool autoMotion = true;   // Motion detected -> Buzzer beeps
bool invertLdr = false;   // Flip if LDR module outputs HIGH in bright light

int tempThresh = 28;
int lightThresh = 35;

bool hasValidDht = false;
float temperature = 0.0;
float humidity = 0.0;
int lightPercent = 50;
bool motionDetected = false;

unsigned long lastDhtRead = 0;
unsigned long lastFastRead = 0;
unsigned long beepUntil = 0;

void runAutomation() {
  bool isDark = (lightPercent < lightThresh);

  if (autoTemp && hasValidDht) {
    fanState = (temperature >= tempThresh);
  }

  if (autoLight) {
    blueLedState = isDark;
  }

  if (autoTemp || autoLight) {
    bool yellowFromTemp = (autoTemp && hasValidDht && temperature < tempThresh);
    bool yellowFromLight = (autoLight && isDark);
    yellowLedState = (yellowFromTemp || yellowFromLight);
  }
}

void applyOutputs() {
  digitalWrite(RELAY_PIN, fanState ? RELAY_ON : RELAY_OFF);
  digitalWrite(BLUE_LED, blueLedState ? HIGH : LOW);
  digitalWrite(YELLOW_LED, yellowLedState ? HIGH : LOW);

  bool motionBeep = (autoMotion && motionDetected && ((millis() / 250) % 2 == 0));
  bool singleBeep = (beepUntil > 0 && millis() < beepUntil);
  buzzerActive = buzzerManual || motionBeep || singleBeep;
  digitalWrite(BUZZER_PIN, buzzerActive ? HIGH : LOW);
}

void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleCSS() {
  server.send_P(200, "text/css", STYLE_CSS);
}

void handleJS() {
  server.send_P(200, "application/javascript", APP_JS);
}

void handleCaptiveRedirect() {
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "");
}

void handleStatus() {
  String json = "{";
  json += "\"hasDht\":" + String(hasValidDht ? "true" : "false") + ",";
  json += "\"temp\":" + String(temperature, 1) + ",";
  json += "\"hum\":" + String(humidity, 0) + ",";
  json += "\"light\":" + String(lightPercent) + ",";
  json += "\"motion\":" + String(motionDetected ? "true" : "false") + ",";
  json += "\"fan\":" + String(fanState ? "true" : "false") + ",";
  json += "\"blue\":" + String(blueLedState ? "true" : "false") + ",";
  json += "\"yellow\":" + String(yellowLedState ? "true" : "false") + ",";
  json += "\"buzzer\":" + String(buzzerActive ? "true" : "false") + ",";
  json += "\"autotemp\":" + String(autoTemp ? "true" : "false") + ",";
  json += "\"autolight\":" + String(autoLight ? "true" : "false") + ",";
  json += "\"automotion\":" + String(autoMotion ? "true" : "false") + ",";
  json += "\"invertLdr\":" + String(invertLdr ? "true" : "false") + ",";
  json += "\"tempThresh\":" + String(tempThresh) + ",";
  json += "\"lightThresh\":" + String(lightThresh);
  json += "}";
  server.send(200, "application/json", json);
}

void handleToggle() {
  String target = server.arg("target");
  if (target == "fan") {
    autoTemp = false;
    fanState = !fanState;
  } else if (target == "blue") {
    autoLight = false;
    blueLedState = !blueLedState;
  } else if (target == "yellow") {
    autoTemp = false;
    autoLight = false;
    yellowLedState = !yellowLedState;
  } else if (target == "buzzer") {
    buzzerManual = !buzzerManual;
  } else if (target == "beep") {
    beepUntil = millis() + 250;
  } else if (target == "autotemp") {
    autoTemp = !autoTemp;
  } else if (target == "autolight") {
    autoLight = !autoLight;
  } else if (target == "automotion") {
    autoMotion = !autoMotion;
  } else if (target == "invertldr") {
    invertLdr = !invertLdr;
  } else if (target == "all_off") {
    autoTemp = false;
    autoLight = false;
    autoMotion = false;
    fanState = false;
    blueLedState = false;
    yellowLedState = false;
    buzzerManual = false;
    beepUntil = 0;
  } else if (target == "auto_all") {
    autoTemp = true;
    autoLight = true;
    autoMotion = true;
    buzzerManual = false;
  }

  runAutomation();
  applyOutputs();
  server.send(200, "text/plain", "OK");
}

void handleConfig() {
  String type = server.arg("type");
  int val = server.arg("val").toInt();
  if (type == "temp") {
    tempThresh = constrain(val, 15, 42);
  } else if (type == "light") {
    lightThresh = constrain(val, 5, 90);
  }
  runAutomation();
  applyOutputs();
  server.send(200, "text/plain", "OK");
}

void setup() {
  Serial.begin(115200);
  pinMode(PIR_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BLUE_LED, OUTPUT);
  pinMode(YELLOW_LED, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  applyOutputs();
  dht.begin();

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(AP_SSID, AP_PASS);
  dnsServer.start(DNS_PORT, "*", apIP);

  server.on("/", handleRoot);
  server.on("/index.html", handleRoot);
  server.on("/Style.css", handleCSS);
  server.on("/JS.js", handleJS);
  server.on("/api/status", handleStatus);
  server.on("/api/toggle", handleToggle);
  server.on("/api/config", handleConfig);

  server.on("/generate_204", handleCaptiveRedirect);
  server.on("/hotspot-detect.html", handleCaptiveRedirect);
  server.on("/connecttest.txt", handleCaptiveRedirect);
  server.on("/ncsi.txt", handleCaptiveRedirect);
  server.onNotFound(handleCaptiveRedirect);

  server.begin();
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();

  unsigned long now = millis();

  // Fast loop (every 100ms): PIR motion + LDR light + buzzer beeping
  if (now - lastFastRead >= 100) {
    lastFastRead = now;

    motionDetected = (digitalRead(PIR_PIN) == HIGH);

    int rawLdr = analogRead(LDR_PIN);
    if (invertLdr) {
      lightPercent = map(constrain(rawLdr, 0, 1023), 0, 1023, 0, 100);
    } else {
      lightPercent = map(constrain(rawLdr, 0, 1023), 0, 1023, 100, 0);
    }

    runAutomation();
  }

  // DHT11 loop (every 2000ms, required by DHT11 hardware)
  if (now - lastDhtRead >= 2000) {
    lastDhtRead = now;
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      temperature = t;
      humidity = h;
      hasValidDht = true;
      runAutomation();
    }
  }

  if (beepUntil > 0 && now >= beepUntil) {
    beepUntil = 0;
  }

  applyOutputs();
}
