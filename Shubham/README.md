# Smart Irrigation & Environment Monitor (ESP32 Standalone + Captive Portal)

An automated smart plant watering and monitoring system running **100% standalone on an ESP32** (no Arduino UNO and no PC server required).

When you connect your phone or laptop to the ESP32 Wi-Fi hotspot **`_ESP_`**, the **Captive Portal (DNS Port 53)** automatically directs you to **`http://192.168.4.1`** and opens the clean live Web GUI.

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
├── README.md                          # Wiring diagrams, ESP32 pinout & upload guide
├── upload.bat                         # One-click Windows compile & flash script
├── upload.ps1                         # PowerShell Arduino CLI uploader
├── esp32_irrigation/
│   ├── esp32_irrigation.ino           # ESP32 firmware (Wi-Fi AP + DNS Port 53 + Web GUI + NVS)
│   └── web_ui.h                       # Embedded Web GUI (PROGMEM)
└── web_preview/
    └── index.html                     # Local browser preview of the Web GUI (offline demo)
```

---

## Components

1. **ESP32 DevKit** (30-pin or 38-pin)
2. **Soil Moisture Sensor** (Capacitive or Resistive module with `AO` pin)
3. **DHT11 Temperature & Humidity Module** (3-pin PCB module)
4. **Dual Channel 5V Relay Module** (e.g. `SRD-05VDC-SL-C`, 30A / 10A)
5. **Water Motor / Mini DC Submersible Pump** (5V–12V depending on your pump)
6. **External Pump Power Supply** (e.g., 5V 2A USB adapter, 4xAA battery pack, or 12V adapter matching your pump)

---

## ESP32 Pinout Summary

| Component | Module Pin | ESP32 Pin | Notes |
| :--- | :--- | :--- | :--- |
| **Soil Moisture Sensor** | `VCC` | `3V3` | **Use 3.3V** so `AO` stays safe for ESP32 ADC (`0–3.3V`) |
| **Soil Moisture Sensor** | `GND` | `GND` | Common ground |
| **Soil Moisture Sensor** | `AO` | `GPIO 34` | ADC1 pin (safe while Wi-Fi AP is active) |
| **DHT11 Module** | `VCC` (`+`) | `3V3` | Works reliably at 3.3V |
| **DHT11 Module** | `GND` (`-`) | `GND` | Common ground |
| **DHT11 Module** | `DATA` (`OUT`) | `GPIO 27` | Uses `DHT sensor library` (`DHT11`) |
| **Dual Relay Module** | `VCC` / `DC+` | `VIN` / `5V` | Relay coils need 5V |
| **Dual Relay Module** | `GND` / `DC-` | `GND` | Common ground |
| **Dual Relay Module** | `IN1` (CH1) | `GPIO 26` | Controls Water Motor (ON when Moisture < Threshold) |
| **Dual Relay Module** | `IN2` (CH2) | `GPIO 25` | Optional Aux Relay Channel (controllable in GUI) |

> **Important Notes:**
> - **Never connect Soil Sensor `AO` powered at `5V` directly to ESP32 `GPIO 34`**, as ESP32 pins are 3.3V max. Always power the Soil Moisture Sensor from **`3V3`**.
> - **Never use ADC2 pins (GPIO 2, 4, 12–15, 25–27) for `analogRead` when Wi-Fi is ON.** `GPIO 34` is on **ADC1**, which works cleanly alongside Wi-Fi.
> - **Relay Polarity:** Most `SRD-05VDC-SL-C` relay boards are **Active-LOW** (default in firmware). If your relay works inverted, flip **Relay Trigger** to **Active-HIGH** directly inside the Web GUI and click **Save Rule to ESP32**.

---

## Wiring Diagram (Dual Channel Relay + Sensors + Water Motor)

```text
  ESP32 DevKit                        Sensors (3.3V Safe)
  ┌────────────┐                      ┌─────────────────────────┐
  │        3V3 ├──────────┬──────────►│ Soil Moisture VCC       │
  │            │          └──────────►│ DHT11 VCC (+)           │
  │        GND ├──────┬───┬──────────►│ Soil Moisture GND       │
  │            │      │   └──────────►│ DHT11 GND (-)           │
  │    GPIO 34 │◄─────┼───────────────┤ Soil Moisture AO        │
  │    GPIO 27 │◄─────┼───────────────┤ DHT11 DATA              │
  │            │      │               └─────────────────────────┘
  │            │      │
  │            │      │               Dual Channel Relay (SRD-05VDC-SL-C)
  │    VIN/5V  ├──────┼──────────────►│ VCC (DC+)               │
  │            │      └──────────────►│ GND (DC-)               │
  │    GPIO 26 ├─────────────────────►│ IN1  (Water Motor CH1)  │
  │    GPIO 25 ├─────────────────────►│ IN2  (Aux Spare CH2)    │
  └────────────┘                      │                         │
                                      │  CH1 COM ◄── Ext Power (+)
                                      │  CH1 NO  ──► Water Motor (+)
                                      └─────────────────────────┘

  External Pump Power (-) ─────────────────────────► Water Motor (-)
```

*(If your Dual Channel 30A Relay Module has High/Low trigger jumpers, set them to **LOW** or leave default and pick `Active-LOW` in the Web GUI. If a 5V optocoupler board won't turn off at 3.3V `HIGH`, remove the `JD-VCC` jumper: connect `JD-VCC` to `5V/VIN` and `VCC` to `3V3`.)*

---

## Uploading Firmware to ESP32

1. Plug your ESP32 into your laptop using a **data-capable USB cable**.
2. Double-click **`upload.bat`** (or run `.\upload.ps1` in PowerShell).
3. If your ESP32 doesn't enter flash mode automatically when `Connecting...` appears, hold the **`BOOT`** button on the ESP32 for 1–2 seconds until flashing starts.

---

## Using the Web GUI

1. Power on the ESP32.
2. On your phone or laptop, connect to Wi-Fi:
   - **Network:** `_ESP_`
   - **Password:** `ESP_123_ab`
3. Your device's **Captive Portal** should automatically open **`http://192.168.4.1`** (if not, open a browser and visit `192.168.4.1`).
4. Set your **Moisture Threshold** (`Turn Motor ON if Moisture < X%`), click **Save Rule to ESP32**, and calibrate Dry (0%) / Wet (100%) in one click!
