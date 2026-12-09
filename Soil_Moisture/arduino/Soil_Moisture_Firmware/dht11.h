#ifndef DHT11_H
#define DHT11_H

#include <Arduino.h>

/**
 * Lightweight, zero-dependency DHT11 reader for Arduino AVR (16 MHz).
 * Reads 40 bits (humidity int, humidity dec, temp int, temp dec, checksum).
 */
class DHT11Sensor {
public:
  explicit DHT11Sensor(uint8_t pin) : _pin(pin) {}

  void begin() {
    pinMode(_pin, INPUT_PULLUP);
  }

  // Returns true on valid checksum read; updates temperature (C) and humidity (%).
  bool read(float &temperatureC, float &humidityPct) {
    uint8_t data[5] = {0, 0, 0, 0, 0};

    // Host start signal: pull LOW >= 18 ms, then release HIGH 20-40 us
    pinMode(_pin, OUTPUT);
    digitalWrite(_pin, LOW);
    delay(20);
    digitalWrite(_pin, HIGH);
    delayMicroseconds(30);
    pinMode(_pin, INPUT_PULLUP);

    // Disable interrupts during bit-level timing
    noInterrupts();

    // Expect sensor response: ~80 us LOW, then ~80 us HIGH
    if (!waitForState(LOW, 100) || !waitForState(HIGH, 100) || !waitForState(LOW, 100)) {
      interrupts();
      return false;
    }

    // Read 40 bits (5 bytes)
    for (uint8_t i = 0; i < 40; i++) {
      // Wait for ~50 us LOW preamble to finish
      if (!waitForState(HIGH, 100)) {
        interrupts();
        return false;
      }

      // Measure duration of HIGH pulse (~26-28 us = 0, ~70 us = 1)
      unsigned long startUs = micros();
      if (!waitForState(LOW, 120)) {
        interrupts();
        return false;
      }
      unsigned long highDuration = micros() - startUs;

      data[i / 8] <<= 1;
      if (highDuration > 45) {
        data[i / 8] |= 1;
      }
    }

    interrupts();

    // Verify 8-bit checksum
    uint8_t checksum = (uint8_t)(data[0] + data[1] + data[2] + data[3]);
    if (checksum != data[4]) {
      return false;
    }

    humidityPct = (float)data[0] + ((float)data[1] * 0.1f);
    temperatureC = (float)data[2] + ((float)data[3] * 0.1f);
    return true;
  }

private:
  uint8_t _pin;

  bool waitForState(uint8_t targetState, unsigned long timeoutUs) {
    unsigned long start = micros();
    while (digitalRead(_pin) != targetState) {
      if ((micros() - start) > timeoutUs) {
        return false;
      }
    }
    return true;
  }
};

#endif
