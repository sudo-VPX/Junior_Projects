# Women Safety Emergency Alert System (ESP8266)

An ESP8266-based standalone emergency alert system designed for women safety. The device creates its own Wi-Fi hotspot, serves a live monitoring web page, reads an emergency alert trigger on **Pin D5** every 500ms, provides hardware **Safe (D6)** and **Danger (D7)** LED indicators, and holds active alerts for **1500ms**.

---

## 📌 Features

1. **Dedicated Hardware LEDs**:
   - **Safe LED (`D6` / GPIO 12)**: Lights up GREEN during normal operation.
   - **Danger LED (`D7` / GPIO 13)**: Lights up RED during an alert condition.
2. **Alert Input with Resistance / LED Support (`D5` / GPIO 14)**:
   - Configured as an input pin that checks every **500ms**.
   - Triggers when `D5` signal is **HIGH**.
   - Supports button/trigger circuits with an inline indicator LED or pull-down resistor to GND.
3. **1500ms Alert Hold Timer**:
   - When an alert is detected, the emergency state is held for at least **1500ms** (1.5 seconds) so pulses or momentary triggers are never missed.
   - Extends automatically if `D5` remains triggered.
4. **Standalone Wi-Fi Hotspot (SoftAP)**:
   - **SSID**: `ESP8266`
   - **Password**: `Protect_Her`
   - **Web Address**: `http://192.168.4.1`
5. **Real-time Web Browser Dashboard**:
   - Polls every 400ms to display immediate status.
   - Live hardware status of Safe LED (`D6`), Danger LED (`D7`), and Pin `D5`.
   - Audio siren alarm (Web Audio API) and vibration alerts.
   - Manual "Mark as Safe / Reset" button.

---

## 🔌 Hardware Pinout & Wiring

| Component | ESP8266 Pin (NodeMCU / D1 Mini) | GPIO | Description / Connection |
| :--- | :--- | :--- | :--- |
| **Alert Input** | **D5** | GPIO 14 | Sampled every 500ms. Trigger: `HIGH` |
| **Safe LED (Green)** | **D6** | GPIO 12 | Connect through 220Ω-330Ω resistor to GND. ON when Safe |
| **Danger LED (Red)** | **D7** | GPIO 13 | Connect through 220Ω-330Ω resistor to GND. ON when Alert |
| **GND** | **GND** | GND | Common Ground for all LEDs & switches |
| **3.3V** | **3V3** | 3.3V | Power supply for pull-up switch / sensors |

---

## 📐 Circuit Schematics

### 1. Alert Trigger Circuit (Pin D5 with inline LED / Resistor to GND)

This circuit allows an indicator LED or resistance between Pin D5 and GND:

```text
               ESP8266 3.3V
                    │
              [ Push Button ]
                    │
                    ├───► ESP8266 Pin D5 (GPIO 14)
                    │
            [ 220Ω - 1kΩ Resistor ]
                    │
             [ LED Anode (+) ]
            [ LED Cathode (-) ]
                    │
               ESP8266 GND
```

- **When Button is NOT Pressed**: The resistor and LED pull Pin D5 down to `GND` (LOW). System remains in **SAFE** state.
- **When Button IS Pressed**: Pin D5 receives 3.3V (`HIGH`), the inline LED lights up, and the ESP8266 triggers the **ALERT**!
- *(Alternative)*: If using a sensor module (Touch TTP223, Vibration SW-420, Tilt):
  - `VCC` ──► `3.3V`
  - `GND` ──► `GND`
  - `OUT` ──► `Pin D5`

---

### 2. Status LEDs Circuit (D6 & D7)

```text
ESP8266 Pin D6 ──► [ 220Ω Resistor ] ──► [ Green LED Anode (+) | Cathode (-) ] ──► GND
ESP8266 Pin D7 ──► [ 220Ω Resistor ] ──► [  Red LED Anode (+)  | Cathode (-) ] ──► GND
```

- **Normal State**: Pin D6 is `HIGH` (Green LED ON), Pin D7 is `LOW` (Red LED OFF).
- **Alert State**: Pin D6 is `LOW` (Green LED OFF), Pin D7 is `HIGH` (Red LED ON) for at least 1500ms.

---

## ⏱️ Timing & Logic Overview

```
[Pin D5 Checked every 500ms]
       │
       ├──► D5 == HIGH? ──► YES ──► Turn ON Danger LED (D7)
       │                             Turn OFF Safe LED (D6)
       │                             Hold Alert for 1500ms
       │                             Sound Browser Siren Alarm
       │
       └──► D5 == LOW?  ──► Has 1500ms expired?
                                     ├──► YES ──► Turn ON Safe LED (D6)
                                     │             Turn OFF Danger LED (D7)
                                     └──► NO  ──► Maintain Danger Alert
```

---

## 🚀 How to Upload & Run

### 1. Arduino IDE Setup
1. Open [Women_Safty.ino](file:///c:/Users/FerroFy/Desktop/Women_Safty/Women_Safty.ino) in Arduino IDE.
2. Ensure ESP8266 board package is installed:
   - Under **Tools -> Board -> ESP8266 Boards**, choose `NodeMCU 1.0 (ESP-12E Module)` or `LOLIN(WEMOS) D1 R2 & mini`.
3. Select your ESP8266 COM Port under **Tools -> Port**.
4. Click **Upload**.

### 2. Verification
1. Open **Serial Monitor** at **115200 baud**.
2. Connect to Wi-Fi SSID: `ESP8266` (Password: `Protect_Her`).
3. Open browser: `http://192.168.4.1`.
4. Check behavior:
   - Safe LED on **D6** is glowing Green.
   - Danger LED on **D7** is OFF.
   - When the button on **D5** is pressed:
     - Danger LED on **D7** turns ON immediately.
     - Safe LED on **D6** turns OFF.
     - Webpage flashes RED with audible alarm.
     - Alert is held for 1500ms before returning to Safe (if button is released).
