/*
 * ============================================================================
 *  Mini Radar System — Arduino Uno + HC-SR04 Ultrasonic Sensor + Servo Motor
 *  Companion sketch for the "Radar GUI" desktop application
 * ============================================================================
 *
 *  WIRING DIAGRAM (Arduino Uno):
 *  -----------------------------
 *  HC-SR04 Ultrasonic Sensor:
 *    - VCC  -> 5V
 *    - GND  -> GND
 *    - TRIG -> Digital Pin 10
 *    - ECHO -> Digital Pin 11
 *
 *  Servo Motor (SG90 / MG90S / MG995):
 *    - Red   (VCC) -> 5V (use external 5V supply + common GND for large servos)
 *    - Brown/Black (GND) -> GND
 *    - Orange/Yellow (SIG) -> Digital Pin 9 (PWM)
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
 *    RANGE:15,165      -> Set sweep min/max angle (0..180)
 *    ANGLE:90          -> Pause and point servo directly to 90 degrees
 */

#include <Servo.h>

// Pin Definitions
const uint8_t SERVO_PIN = 9;
const uint8_t TRIG_PIN  = 10;
const uint8_t ECHO_PIN  = 11;

// Serial & Ultrasonic Constants
const unsigned long BAUD_RATE        = 9600;
const unsigned long ECHO_TIMEOUT_US  = 25000UL; // ~430 cm max timeout so servo never stalls
const float         MAX_VALID_CM     = 400.0;
const float         MIN_VALID_CM     = 2.0;

// Sweep Configuration
int minAngle    = 15;
int maxAngle    = 165;
int currentAngle = 15;
int stepDir     = 1;        // +1 forward, -1 reverse
int stepDelayMs = 25;       // Sweep speed (ms per degree)
bool isPaused   = false;

Servo radarServo;
String cmdBuffer = "";
unsigned long lastStepTime = 0;

void setup() {
  Serial.begin(BAUD_RATE);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  radarServo.attach(SERVO_PIN);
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
    return -1.0; // No echo / out of range
  }

  // Speed of sound ~ 343 m/s -> 0.0343 cm/us (round trip / 2)
  float distance = (duration * 0.0343f) * 0.5f;
  if (distance < MIN_VALID_CM || distance > MAX_VALID_CM) {
    return -1.0;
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
}
