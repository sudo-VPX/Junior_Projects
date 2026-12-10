``` bash
pip install -r requirements.txt
```

# Multi-Sensor Smart Security and Safety Monitor (`ProJect_ESP8266`)

> **Team Name & No.:** Watchtower (Team No. 3)  
> **Board Used:** ESP8266 (NodeMCU 1.0 / ESP-12E Module)  
> **Default PIN:** `7777`  
> **Web Control Wi-Fi:** Connect to **`Watchtower_Team3`** (password: **`12345678`**) and open **`http://192.168.4.1`**  
> **USB Live Bridge (PC):** Run `pip install -r requirements.txt` then `python live_bridge.py` (auto-opens `http://localhost:8080`)  
> **ThingSpeak Cloud Channel:** [`3606277` (`watchtower`)](https://thingspeak.mathworks.com/channels/3606277/private_show) (auto-uploads every 16s)

---

## Team Members

| S.No | Student ID |
| :--- | :--- |
| 1 | `2611981049` |
| 2 | `2611981056` |
| 3 | `2611981066` |
| 4 | `2611981067` |
| 5 | `2611981068` |

---

## Problem Statement

Basic door alarms depend on a single sensor, so they either raise false alarms (a pet, a shadow) or miss real threats. Hostel rooms, labs, and small shops are left unmonitored when the owner is away, and fire and gas alarms are usually handled by separate devices that do not talk to the security system.

---

## Proposed Solution (ESP8266 + Web & Keyboard Control)

An ESP8266-based multi-sensor security & safety monitor:

- **HC-SR04 Ultrasonic Sensor:** Triggers a **Warning** when someone approaches within **50 cm** (2 consecutive hits). If the correct PIN is not entered within **10 seconds**, it switches to **Intrusion**.
- **Web Keypad, PC/Phone Keyboard & Serial Monitor PIN Input:**
  - Built-in Wi-Fi Access Point (`Watchtower_Team3` / `12345678`) serves a live dashboard + clickable keypad at **`http://192.168.4.1`**.
  - Supports **physical keyboard input** directly on the webpage (`0–9` digits, `Enter` to submit, `Backspace` to delete, `Esc` to clear) as well as **Serial Monitor** (`7777#`).
  - **Three wrong PINs in a row** trigger an **Intrusion** alert.
- **MQ-2 Gas/Smoke Sensor:** Raises a separate **Fire** alarm whenever gas/smoke crosses the limit (`450`), even when disarmed (after a **20-second warm-up** on startup).
- **AM2302 (DHT22) Sensor:** Live temperature (`°C`) and humidity (`%`) monitoring.
- **16x2 I2C LCD, Buzzer, Red & Green LEDs, Web UI & Serial Monitor:** Live readings and alerts across all **5 modes**:
  1. **DISARMED** — Green LED solid ON, Red LED OFF, Buzzer OFF
  2. **ARMED** — Green LED slow blink, Red LED OFF, Buzzer OFF
  3. **WARNING** — Red LED fast blink, Green LED OFF, Buzzer intermittent beep (10s countdown)
  4. **INTRUSION** — Red LED rapid flash, Green LED OFF, Buzzer continuous urgent alarm
  5. **FIRE** — Red LED double-flash SOS, Green LED OFF, Buzzer dual-pulse fire siren

---

## SDGs Focused

- **SDG 3:** Good Health and Well-being
- **SDG 9:** Industry, Innovation and Infrastructure
- **SDG 11:** Sustainable Cities and Communities

## Applications

- Hostel rooms and PG accommodation
- College labs and classrooms with costly equipment
- Small shops and offices
- Homes, for both security and fire/gas safety
- Storage rooms and server/equipment rooms

---

## Complete Wiring Table (NodeMCU ESP8266)

### Power & Ground Rails (Connect First)
| Wire # | From (ESP8266) | Connect To (Breadboard) | Purpose |
| :---: | :--- | :--- | :--- |
| **1** | `GND` | **Blue `-` Rail** | Common Ground for all modules |
| **2** | `VIN` (or `VU`) | **Red `+` Rail (5V)** | 5V power for LCD, HC-SR04, MQ-2 |
| **3** | `3V3` | **Empty Row (3.3V)** | 3.3V power for DHT22 & Green LED resistor |

### Sensors, 16x2 I2C LCD, Buzzer & LEDs
| Wire # | Component | Component Pin | Connect To | Notes |
| :---: | :--- | :--- | :--- | :--- |
| **4** | **16x2 I2C LCD** | `GND` | **Breadboard `GND` Rail** | — |
| **5** | **16x2 I2C LCD** | `VCC` | **Breadboard `5V` (`VIN`) Rail** | Needs 5V for backlight/contrast |
| **6** | **16x2 I2C LCD** | `SDA` | **`ESP8266 D2` (`GPIO4`)** | Direct wire (`0x27` / `0x3F` auto-detected) |
| **7** | **16x2 I2C LCD** | `SCL` | **`ESP8266 D1` (`GPIO5`)** | Direct wire |
| **8** | **HC-SR04 Ultrasonic** | `VCC` | **Breadboard `5V` (`VIN`) Rail** | — |
| **9** | **HC-SR04 Ultrasonic** | `GND` | **Breadboard `GND` Rail** | — |
| **10** | **HC-SR04 Ultrasonic** | `TRIG` | **`ESP8266 D5` (`GPIO14`)** | Direct wire |
| **11** | **HC-SR04 Ultrasonic** | `ECHO` | **`1 kΩ` → `ESP8266 D6` (`GPIO12`)** | Also add **`2 kΩ`** from `D6` to `GND` (5V→3.3V divider) |
| **12** | **DHT22 (4-Pin White Box)** | **Pin 1 (Far Left)** (`VCC`) | **Breadboard `3.3V` Row** | Hold grid front facing you, pins down |
| **13** | **DHT22 (4-Pin White Box)** | **Pin 2 (2nd from Left)** (`DATA`) | **`ESP8266 D7` (`GPIO13`)** | Add `10 kΩ` pull-up from `D7` to `3.3V` (recommended) |
| — | **DHT22 (4-Pin White Box)** | **Pin 3 (3rd from Left)** (`NC`) | *Not Connected* | Leave empty |
| **14** | **DHT22 (4-Pin White Box)** | **Pin 4 (Far Right)** (`GND`) | **Breadboard `GND` Rail** | — |
| **15** | **MQ-2 Gas/Smoke** | `VCC` | **Breadboard `5V` (`VIN`) Rail** | — |
| **16** | **MQ-2 Gas/Smoke** | `GND` | **Breadboard `GND` Rail** | — |
| **17** | **MQ-2 Gas/Smoke** | `AO` | **`ESP8266 A0` (`ADC0`)** | Leave `DO` disconnected |
| **18** | **Buzzer** | `+` (Long leg) | **`ESP8266 D0` (`GPIO16`)** | Active buzzer (`BUZZER_PASSIVE 0`) |
| **19** | **Buzzer** | `-` (Short leg) | **Breadboard `GND` Rail** | — |
| **20** | **Red LED** | `+` (Long leg) | **`220 Ω` → `ESP8266 D8` (`GPIO15`)** | Boot-safe LOW |
| **21** | **Red LED** | `-` (Short leg) | **Breadboard `GND` Rail** | — |
| **22** | **Green LED** | `+` (Long leg) | **`220 Ω` → Breadboard `3.3V` Row** | Active-LOW wiring |
| **23** | **Green LED** | `-` (Short leg) | **`ESP8266 D4` (`GPIO2`)** | Keeps `GPIO2` HIGH at boot |

### HC-SR04 Echo Voltage Divider
```text
  HC-SR04 ECHO (5V) ----> [ 1 kΩ ] ----> NodeMCU D6 (GPIO12)
                                       |
                                   [ 2 kΩ ]
                                       |
                                      GND
```

---

## How to Use Web & Keyboard Control

1. Power the ESP8266 via USB.
2. On your phone or laptop, connect to Wi-Fi network **`Watchtower_Team3`** (password: **`12345678`**).
3. Open your browser and go to **`http://192.168.4.1`**.
4. Enter PIN **`7777`** using either:
   - The **on-screen keypad buttons** (`#` to submit), **or**
   - Your **laptop/phone keyboard** (`7777` then press **`Enter`**).
5. You can also control/monitor via **Serial Monitor (`115200` baud)**:
   - `7777#` or `PIN:7777` — Submit PIN
   - `STATUS` — Print current mode, sensor values, LCD address, and AP IP
   - `JSON` — Print full JSON telemetry snapshot
   - `CLOUD` — Trigger an immediate ThingSpeak cloud upload (when Wi-Fi Station is connected)
   - `WIFI:SSID,PASS` — Connect ESP8266 directly to a router/hotspot (saved in EEPROM; send `WIFI:` to revert to AP Only)
   - `HELP` — List commands

---

## ThingSpeak Cloud Upload (`Channel 3606277`)

Live telemetry uploads automatically to **[ThingSpeak Channel 3606277](https://thingspeak.mathworks.com/channels/3606277/private_show)** every **16 seconds** (and on mode changes after the 15s ThingSpeak rate-limit window) through any of these three paths:

1. **PC USB Live Bridge (`live_bridge.py`)** — Plug the ESP8266 into your PC via USB and run `python live_bridge.py`. The PC bridge uploads live data automatically to ThingSpeak and shows upload status + recent feed entries in `http://localhost:8080`.
2. **Web Serial (`index.html`)** — Open `index.html` in Chrome/Edge, click **USB Serial**, and the browser uploads directly to ThingSpeak.
3. **Direct ESP8266 Wi-Fi (Optional, no PC needed)** — Open **Direct ESP8266 Wi-Fi Uplink** on the dashboard (or send `WIFI:SSID,PASS` over Serial, or set `DEFAULT_STA_SSID`/`DEFAULT_STA_PASS` in `ProJect_ESP8266.ino`) so the ESP8266 uploads directly to ThingSpeak over Wi-Fi while keeping the `Watchtower_Team3` AP active.

### ThingSpeak Channel Field Mapping

In **ThingSpeak → Channel 3606277 → Channel Settings**, enable **Fields 1–5** with these labels:

| Field | Sensor / Telemetry | Notes |
| :---: | :--- | :--- |
| `field1` | **Gas / Smoke (ADC)** | MQ-2 raw reading (`0–1023`, Fire ≥ `450`) |
| `field2` | **Distance (cm)** | HC-SR04 ultrasonic reading (`-1` if out of range) |
| `field3` | **Temperature (°C)** | DHT22 temperature (sent when sensor is ready) |
| `field4` | **Humidity (%)** | DHT22 relative humidity (sent when sensor is ready) |
| `field5` | **Mode Code** | `0`=DISARMED, `1`=ARMED, `2`=WARNING, `3`=INTRUSION, `4`=FIRE |
| `status` | **Status Summary** | Mode, sensor values, and latest event text |
