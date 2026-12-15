# Smart Irrigation & Environment Monitor (Standalone Wi-Fi AP + Captive Portal)

An automated plant watering and environment monitoring system running **100% standalone** on **ESP8266 (NodeMCU / D1 Mini)** or **ESP32** — with **no Arduino UNO** and **no PC server** required.

When you connect your phone or laptop to the Wi-Fi hotspot **`_ESP_`**, the **Captive Portal (DNS Port 53)** automatically directs you to **`http://192.168.4.1`** and opens the Web GUI.

---

## Wi-Fi & Captive Portal Details

- **Wi-Fi SSID:** `_ESP_`
- **Wi-Fi Password:** `ESP_123_ab`
- **Web GUI IP:** `192.168.4.1` (HTTP Port `80`)
- **Captive Portal DNS:** Port `53` (`DNSServer` resolves all domains to `192.168.4.1`)

---

## Project Structure

```text
Shubham/
├── README.md                          # Wiring diagrams, pinouts & upload guide
├── upload.bat                         # One-click Windows compile & flash script
├── upload.ps1                         # Auto-detects ESP8266 vs ESP32 & flashes COM port
├── esp32_irrigation/
│   ├── esp32_irrigation.ino           # Firmware (Wi-Fi AP + DNS Port 53 + Web GUI + Flash save)
│   └── web_ui.h                       # Embedded Web GUI (PROGMEM)
└── web_preview/
    └── index.html                     # Local browser preview of the Web GUI (offline demo)
```

---

## Components

1. **ESP8266 (NodeMCU / D1 Mini)** — *or* **ESP32 DevKit**
2. **Soil Moisture Sensor** (Capacitive or Resistive module with `AO` pin)
3. **DHT11 Temperature & Humidity Module** (3-pin PCB module)
4. **Dual Channel 5V Relay Module** (`SRD-05VDC-SL-C`, 30A / 10A)
5. **Water Motor / Mini DC Submersible Pump**
6. **External Pump Power Supply** (e.g., 5V 2A adapter, 4xAA battery pack, or 12V supply matching your motor)

---

## Hardware Pinout & Wiring

### Option A: ESP8266 (NodeMCU / Wemos D1 Mini — Currently Connected on `COM11`)

| Component | Module Pin | NodeMCU Label | GPIO | Notes |
| :--- | :--- | :--- | :--- | :--- |
| **Soil Moisture Sensor** | `VCC` | `3V3` | — | Use `3V3` so `AO` stays safe for ADC |
| **Soil Moisture Sensor** | `GND` | `GND` | — | Common ground |
| **Soil Moisture Sensor** | `AO` | `A0` | `ADC0` | Analog moisture input (`0–1023`) |
| **DHT11 Module** | `VCC` (`+`) | `3V3` | — | 3.3V power |
| **DHT11 Module** | `GND` (`-`) | `GND` | — | Common ground |
| **DHT11 Module** | `DATA` (`OUT`) | `D2` | `GPIO 4` | DHT11 temperature & humidity |
| **Dual Relay Module** | `VCC` / `DC+` | `VIN` / `VV` | — | 5V from USB `VIN`/`VU` (or external 5V +) |
| **Dual Relay Module** | `GND` / `DC-` | `GND` | — | Common ground |
| **Dual Relay Module** | `IN1` (CH1) | `D5` | `GPIO 14` | Controls Water Motor (ON when Moisture < Threshold) |
| **Dual Relay Module** | `IN2` (CH2) | `D6` | `GPIO 12` | Optional Aux Relay Channel (toggleable in GUI) |

### Option B: ESP32 DevKit (If you switch to an ESP32 board)

| Component | Module Pin | ESP32 Pin | Notes |
| :--- | :--- | :--- | :--- |
| **Soil Moisture Sensor** | `VCC` / `GND` / `AO` | `3V3` / `GND` / `GPIO 34` | `GPIO 34` is ADC1 (safe with Wi-Fi) |
| **DHT11 Module** | `VCC` / `GND` / `DATA` | `3V3` / `GND` / `GPIO 27` | 3.3V power |
| **Dual Relay Module** | `VCC` / `GND` / `IN1` / `IN2` | `VIN (5V)` / `GND` / `GPIO 26` / `GPIO 25` | Auto-selected by `upload.ps1` |

---

## Wiring Diagram (Dual Channel Relay `SRD-05VDC-SL-C` + Sensors + Water Motor)

```text
  NodeMCU ESP8266                     Sensors (3.3V)
  ┌──────────────┐                    ┌─────────────────────────┐
  │          3V3 ├────────┬──────────►│ Soil Moisture VCC       │
  │              │        └──────────►│ DHT11 VCC (+)           │
  │          GND ├────┬───┬──────────►│ Soil Moisture GND       │
  │              │    │   └──────────►│ DHT11 GND (-)           │
  │           A0 │◄───┼───────────────┤ Soil Moisture AO        │
  │     D2 (G4)  │◄───┼───────────────┤ DHT11 DATA              │
  │              │    │               └─────────────────────────┘
  │              │    │
  │              │    │               Dual Channel Relay (SRD-05VDC-SL-C)
  │      VIN/5V  ├────┼──────────────►│ VCC / DC+ (5V Coil)     │
  │              │    └──────────────►│ GND / DC-               │
  │     D5 (G14) ├───────────────────►│ IN1  (Water Motor CH1)  │
  │     D6 (G12) ├───────────────────►│ IN2  (Aux Spare CH2)    │
  └──────────────┘                    │                         │
                                      │  CH1 COM ◄── Ext Power (+)
                                      │  CH1 NO  ──► Water Motor (+)
                                      └─────────────────────────┘

  External Pump Power (-) ─────────────────────────► Water Motor (-)
```

> **Relay Polarity & 3.3V Trigger Tips:**
> - Most `SRD-05VDC-SL-C` relay boards are **Active-LOW** (enabled by default). If your relay turns ON when GUI says OFF, change **Relay Trigger** to **Active-HIGH** in the Web GUI and click **Save Rule to Flash**.
> - If your 30A Dual Relay board has High/Low trigger jumper pins (`H/L`), set them to **L** (or match your GUI setting).
> - Never power the Water Motor directly from `3V3` or GPIO pins — always switch the motor's **external power supply** through Relay Channel 1 **`COM`** and **`NO`**.

---

## Uploading Firmware

1. Connect your ESP8266 or ESP32 via a **data-capable USB cable**.
2. Double-click **`upload.bat`** (or run `.\upload.ps1`). It automatically detects `ESP8266` vs `ESP32` and flashes the matching build.

---

## Using the Web GUI

1. Power on the board.
2. Connect to Wi-Fi **`_ESP_`** with password **`ESP_123_ab`**.
3. Your device's **Captive Portal** should automatically pop up **`http://192.168.4.1`** (or open any browser to `192.168.4.1`).
4. Set your **Moisture Threshold** (`Turn Motor ON if Moisture < X%`), click **Save Rule to Flash**, and use **Use = Dry** / **Use = Wet** to calibrate your soil sensor in one click.
