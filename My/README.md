# Radar GUI — Mini Ultrasonic Radar System

Desktop radar application + ESP8266 (and Arduino Uno) code for an **HC-SR04 Ultrasonic Sensor + Servo Motor** mini radar system.

## Folder Structure

- `Radar GUI.exe` — Standalone desktop app launcher (opens the native **Radar GUI** window directly, not in a browser)
- `app.py` — PyWebView desktop window & Serial port backend
- `arduino/Radar_ESP8266/Radar_ESP8266.ino` — ESP8266 sketch (NodeMCU / Wemos D1 Mini / ESP-12)
- `arduino/Radar_Uno/Radar_Uno.ino` — Legacy Arduino Uno sketch
- `ui/` — Radar canvas interface (`index.html`, `styles.css`, `app.js`)
- `assets/` — Custom app icon and launcher source
- `snapshots/` — Saved radar PNG screenshots (created when you click **Snapshot**)

## Wiring (ESP8266)

| Component | Pin | ESP8266 Pin |
|---|---|---|
| **Servo Motor** | Red (VCC) | `VIN` / `5V` |
| **Servo Motor** | Brown/Black (GND) | `GND` |
| **Servo Motor** | Orange/Yellow (SIG) | `D5` (`GPIO14`) |
| **HC-SR04** | VCC | `VIN` / `5V` |
| **HC-SR04** | GND | `GND` |
| **HC-SR04** | TRIG | `D6` (`GPIO12`) |
| **HC-SR04** | ECHO | `D7` (`GPIO13`) *(use a 1kΩ/2kΩ 3.3V voltage divider)* |

## Quick Start

1. Open `arduino/Radar_ESP8266/Radar_ESP8266.ino` in the Arduino IDE and upload it to your **ESP8266** (make sure the Arduino IDE Serial Monitor is closed afterward).
2. Double-click **`Radar GUI.exe`** in `Desktop\Radar`.
3. Select your Arduino COM port from the **COM Port** dropdown (click **Scan** if needed) and click **Connect**.
4. You can also click **Simulate** in the top bar anytime to preview the live radar without hardware connected.

## Features

- Real-time 180° phosphor sweep scope with fading echo persistence and target contour lines
- Proximity alert zone with dashed boundary arc and optional sonar ping audio
- Live servo controls: Pause/Resume, Sweep Speed (`Slow`/`Normal`/`Fast`), Sweep Arc (`15°–165°` / `0°–180°`), and **Click-to-Aim** anywhere on the radar canvas
- Three phosphor color themes (**Emerald**, **Amber**, **Cyan**), horizontal flip (`0° ↔ 180°`), and PNG snapshot export
