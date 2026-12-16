/*
 * ============================================================================
 *  Mini Radar System — ESP8266 + HC-SR04 Ultrasonic Sensor + Servo Motor
 *  Companion sketch for "Radar GUI" (USB Serial) + ThingSpeak Cloud Upload
 * ============================================================================
 *
 *  WIRING DIAGRAM (All Connections Wired — ESP8266 NodeMCU / Wemos D1 Mini):
 *  --------------------------------------------------------------------------
 *  1. HC-SR04 Ultrasonic Sensor -> ESP8266:
 *     - VCC  ---> VIN / 5V  (Use VU on LoLin V3, VIN on Amica V2)
 *     - GND  ---> GND       (Common Ground)
 *     - TRIG ---> D6        (GPIO12)
 *     - ECHO ---> D7        (GPIO13)  [Use 1k + 2k voltage divider: 5V -> 3.3V]
 *                           (ECHO -> 1k ohm -> D7 -> 2k ohm -> GND)
 *
 *  2. Servo Motor (SG90 / MG90S) -> ESP8266:
 *     - Red         (VCC) ---> VIN / 5V  (or external 5V + common GND)
 *     - Brown/Black (GND) ---> GND       (Common Ground)
 *     - Orange/Yel  (SIG) ---> D5        (GPIO14)
 *
 *  3. PC Connection:
 *     - ESP8266 Micro-USB / USB-C ---> PC USB Port (9600 baud Serial)
 *
 *  THINGSPEAK CLOUD INTEGRATION:
 *  -----------------------------
 *  - Channel URL : https://thingspeak.mathworks.com/channels/3606277/private_show
 *  - Field 1     : Closest detected distance (cm), or -1 if clear
 *  - Field 2     : Angle (degrees) of that reading
 *  - Upload rate : Every 16 seconds (ThingSpeak free tier requires >= 15s)
 *
 *  SERIAL PROTOCOL (9600 baud):
 *  ----------------------------
 *  Outputs:  "<angle>,<distance_cm>\n"   (e.g., "90,34.5\n", or "90,-1.0\n" if clear)
 *  Commands:
 *    PAUSE / RESUME / SPEED:FAST / SPEED:NORMAL / SPEED:SLOW
 *    DELAY:<ms> / RANGE:<min>,<max> / ANGLE:<deg>
 */

#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <Servo.h>

// WiFi & ThingSpeak Configuration
const char* WIFI_SSID          = "FerroFy";
const char* WIFI_PASS          = "FerroFy_FFy";
const char* THINGSPEAK_API_KEY = "9YDMD28QVJFW5KN0"; // Channel 3606277
const unsigned long THINGSPEAK_INTERVAL_MS = 16000UL;  // >= 15s for ThingSpeak free tier

// Safe boot-friendly ESP8266 GPIO pins
const uint8_t SERVO_PIN = 14; // D5 on NodeMCU / Wemos D1 Mini
const uint8_t TRIG_PIN  = 12; // D6 on NodeMCU / Wemos D1 Mini
const uint8_t ECHO_PIN  = 13; // D7 on NodeMCU / Wemos D1 Mini

// Serial & Ultrasonic Constants
const unsigned long BAUD_RATE       = 9600;
const unsigned long ECHO_TIMEOUT_US = 24000UL; // ~410 cm max timeout so servo never stalls
const float         MAX_VALID_CM    = 400.0f;
const float         MIN_VALID_CM    = 2.0f;

// Sweep Configuration
int minAngle     = 15;
int maxAngle     = 165;
int currentAngle = 15;
int stepDir      = 1;        // +1 forward, -1 reverse
int stepDelayMs  = 25;       // Sweep speed (ms per degree)
bool isPaused    = false;

// Cloud Upload Tracking (closest target in current 16s window)
float bestDistanceCm = -1.0f;
int   bestAngle      = 90;
unsigned long lastUploadTime = 0;

Servo radarServo;
String cmdBuffer = "";
unsigned long lastStepTime = 0;

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("# Connecting to WiFi");

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 8000UL) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("# WiFi Connected: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("# WiFi not connected yet (radar will keep running and retry)");
  }
}

void setup() {
  Serial.begin(BAUD_RATE);
  delay(50);
  Serial.println(); // Separate from 74880 baud ESP8266 bootROM output

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  // Explicit 544-2400 us pulse range gives full 0-180 deg sweep on ESP8266
  radarServo.attach(SERVO_PIN, 544, 2400);
  radarServo.write(currentAngle);
  delay(300);

  connectWiFi();
  lastUploadTime = millis();
}

float singlePingCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, ECHO_TIMEOUT_US);
  if (duration == 0) {
    return -1.0f; // No echo / out of range
  }

  // Speed of sound ~ 343 m/s -> 0.0343 cm/us (round trip / 2)
  float distance = (duration * 0.0343f) * 0.5f;
  if (distance < MIN_VALID_CM || distance > MAX_VALID_CM) {
    return -1.0f;
  }
  return distance;
}

float measureDistanceCm() {
  float r1 = singlePingCm();
  if (r1 < 0.0f) {
    return -1.0f; // Fast exit when path is clear so sweep stays smooth
  }

  // Take 2 quick extra samples and return the median to reject ultrasonic spikes
  delayMicroseconds(1500);
  float r2 = singlePingCm();
  if (r2 < 0.0f) {
    return r1;
  }

  delayMicroseconds(1500);
  float r3 = singlePingCm();
  if (r3 < 0.0f) {
    return (r1 + r2) * 0.5f;
  }

  if ((r1 <= r2 && r2 <= r3) || (r3 <= r2 && r2 <= r1)) return r2;
  if ((r2 <= r1 && r1 <= r3) || (r3 <= r1 && r1 <= r2)) return r1;
  return r3;
}

void sendReading(int angle, float distance) {
  Serial.print(angle);
  Serial.print(',');
  Serial.println(distance, 1);

  // Track closest valid target for the next ThingSpeak upload
  if (distance > 0.0f) {
    if (bestDistanceCm < 0.0f || distance < bestDistanceCm) {
      bestDistanceCm = distance;
      bestAngle = angle;
    }
  }
}

void uploadToThingSpeakIfDue() {
  unsigned long now = millis();
  if (now - lastUploadTime < THINGSPEAK_INTERVAL_MS) {
    return;
  }
  lastUploadTime = now;

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("# ThingSpeak skipped: WiFi disconnected");
    return;
  }

  float uploadDist = bestDistanceCm;
  int uploadAngle = (bestDistanceCm > 0.0f) ? bestAngle : currentAngle;

  // Reset window after capturing values
  bestDistanceCm = -1.0f;
  bestAngle = currentAngle;

  WiFiClient client;
  HTTPClient http;
  http.setTimeout(1500);

  String url = String("http://api.thingspeak.com/update?api_key=") +
               THINGSPEAK_API_KEY +
               "&field1=" + String(uploadDist, 1) +
               "&field2=" + String(uploadAngle);

  if (http.begin(client, url)) {
    int httpCode = http.GET();
    Serial.print("# ThingSpeak HTTP: ");
    Serial.println(httpCode);
    http.end();
  } else {
    Serial.println("# ThingSpeak begin failed");
  }
}

void handleCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();
  if (cmd.length() == 0) return;

  if (cmd == "PAUSE") {
    isPaused = true;
  } else if (cmd == "RESUME") {
    isPaused = false;
  } else if (cmd == "SPEED:FAST") {
    stepDelayMs = 12;
  } else if (cmd == "SPEED:NORMAL") {
    stepDelayMs = 25;
  } else if (cmd == "SPEED:SLOW") {
    stepDelayMs = 45;
  } else if (cmd.startsWith("DELAY:")) {
    int val = cmd.substring(6).toInt();
    stepDelayMs = constrain(val, 8, 200);
  } else if (cmd.startsWith("RANGE:")) {
    int commaIdx = cmd.indexOf(',', 6);
    if (commaIdx > 6) {
      int lo = constrain(cmd.substring(6, commaIdx).toInt(), 0, 175);
      int hi = constrain(cmd.substring(commaIdx + 1).toInt(), lo + 5, 180);
      minAngle = lo;
      maxAngle = hi;
      currentAngle = constrain(currentAngle, minAngle, maxAngle);
    }
  } else if (cmd.startsWith("ANGLE:")) {
    int target = constrain(cmd.substring(6).toInt(), 0, 180);
    isPaused = true;
    currentAngle = target;
    radarServo.write(currentAngle);
    delay(25);
    sendReading(currentAngle, measureDistanceCm());
  }
}

void readSerialCommands() {
  while (Serial.available() > 0) {
    char ch = (char)Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (cmdBuffer.length() > 0) {
        handleCommand(cmdBuffer);
        cmdBuffer = "";
      }
    } else if (cmdBuffer.length() < 48) {
      cmdBuffer += ch;
    }
  }
}

void loop() {
  readSerialCommands();
  uploadToThingSpeakIfDue();

  unsigned long now = millis();
  if (now - lastStepTime < (unsigned long)stepDelayMs) {
    yield();
    return;
  }
  lastStepTime = now;

  if (isPaused) {
    float dist = measureDistanceCm();
    sendReading(currentAngle, dist);
    delay(60);
    return;
  }

  radarServo.write(currentAngle);
  float distance = measureDistanceCm();
  sendReading(currentAngle, distance);

  currentAngle += stepDir;
  if (currentAngle >= maxAngle) {
    currentAngle = maxAngle;
    stepDir = -1;
  } else if (currentAngle <= minAngle) {
    currentAngle = minAngle;
    stepDir = 1;
  }

  yield();
}
