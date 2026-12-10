/*
 * ============================================================================
 *  Mini Radar System — ESP8266 + HC-SR04 Ultrasonic Sensor + Servo Motor
 *  Companion sketch for the "Radar GUI" desktop application
 * ============================================================================
 *
 *  WIRING DIAGRAM (ESP8266 — NodeMCU / Wemos D1 Mini / ESP-12E/F):
 *  ----------------------------------------------------------------
 *  HC-SR04 Ultrasonic Sensor:
 *    - VCC  -> VIN / 5V (USB 5V)
 *    - GND  -> GND
 *    - TRIG -> GPIO12 (D6 on NodeMCU / D1 Mini)
 *    - ECHO -> GPIO13 (D7 on NodeMCU / D1 Mini)  [Use 1k + 2k voltage divider: 5V -> 3.3V]
 *
 *  Servo Motor (SG90 / MG90S / MG995):
 *    - Red   (VCC) -> VIN / 5V (use external 5V supply + common GND for large servos)
 *    - Brown/Black (GND) -> GND
 *    - Orange/Yellow (SIG) -> GPIO14 (D5 on NodeMCU / D1 Mini)
 *
 *  SERIAL PROTOCOL (9600 baud):
 *  ----------------------------
 *  Outputs:  "<angle>,<distance_cm>\n"   (e.g., "90,34.5\n", or "90,-1.0\n" if clear)
 *  Commands:
 *    PAUSE             -> Pause sweep
 *    RESUME            -> Resume sweep
 *    SPEED:FAST        -> 12 ms per degree
 *    SPEED:NORMAL      -> 25 ms per degree
 *    SPEED:SLOW        -> 45 ms per degree
 *    DELAY:<ms>        -> Custom ms per degree (8..200)
 *    RANGE:15,165      -> Set sweep min/max angle (0..180)
 *    ANGLE:90          -> Pause and point servo directly to 90 degrees
 */

#include <ESP8266WiFi.h>
#include <Servo.h>

// Safe boot-friendly ESP8266 GPIO pins (numeric GPIOs work across all ESP8266 boards)
const uint8_t SERVO_PIN = 14; // D5 on NodeMCU / Wemos D1 Mini
const uint8_t TRIG_PIN  = 12; // D6 on NodeMCU / Wemos D1 Mini
const uint8_t ECHO_PIN  = 13; // D7 on NodeMCU / Wemos D1 Mini

// Serial & Ultrasonic Constants
const unsigned long BAUD_RATE       = 9600;
const unsigned long ECHO_TIMEOUT_US = 25000UL; // ~430 cm max timeout so servo never stalls
const float         MAX_VALID_CM    = 400.0f;
const float         MIN_VALID_CM    = 2.0f;

// Sweep Configuration
int minAngle     = 15;
int maxAngle     = 165;
int currentAngle = 15;
int stepDir      = 1;        // +1 forward, -1 reverse
int stepDelayMs  = 25;       // Sweep speed (ms per degree)
bool isPaused    = false;

Servo radarServo;
String cmdBuffer = "";
unsigned long lastStepTime = 0;

void setup() {
  // Disable WiFi radio to reduce current spikes while driving the servo over USB
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  WiFi.forceSleepBegin();
  delay(1);

  Serial.begin(BAUD_RATE);
  delay(50);
  Serial.println(); // Separate from 74880 baud ESP8266 bootROM output

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  // Explicit 544-2400 us pulse range gives full 0-180 deg sweep on ESP8266 (default is 1000-2000)
  radarServo.attach(SERVO_PIN, 544, 2400);
  radarServo.write(currentAngle);
  delay(400);
}

float measureDistanceCm() {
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

void sendReading(int angle, float distance) {
  Serial.print(angle);
  Serial.print(',');
  Serial.println(distance, 1);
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
    delay(20);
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

  unsigned long now = millis();
  if (now - lastStepTime < (unsigned long)stepDelayMs) {
    yield();
    return;
  }
  lastStepTime = now;

  if (isPaused) {
    // Still report live distance while paused / manually aimed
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
