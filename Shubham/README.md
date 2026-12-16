# Smart Irrigation & Environment Monitor (Arduino)

An automated plant watering and environment monitoring system running on **Arduino Uno / Nano** (`ATmega328P`), with **DHT11**, **Soil Moisture Sensor**, **5V Relay Module**, and a **Water Motor**.

Settings (moisture threshold, hysteresis, dry/wet calibration, and relay polarity) are saved in **EEPROM** and can be viewed or adjusted over the **Serial Monitor (`9600` baud)**.

---

## Project Structure

```text
Shubham/
├── README.md                          # Wiring diagram, pinouts & Web Dashboard guide
├── start_dashboard.bat                # One-click Web Dashboard launcher (http://localhost:8080)
├── upload.bat                         # One-click Windows compile & upload script
├── upload.ps1                         # Auto-detects Arduino COM port & flashes sketch
├── arduino_irrigation/
│   └── arduino_irrigation.ino         # Arduino firmware (DHT11 + Soil + Relay + EEPROM + JSON)
└── web_dashboard/
    ├── server.py                      # Python USB-Serial <-> HTTP bridge
    └── index.html                     # Live Web Dashboard UI
```

---

## Components

1. **Arduino Uno / Nano** (`ATmega328P`)
2. **DHT11 Temperature & Humidity Module** (3-pin PCB module with built-in pull-up resistor)
3. **Soil Moisture Sensor** (Capacitive or Resistive module with `AO` pin)
4. **5V Relay Module** (Single or Dual Channel `SRD-05VDC-SL-C`)
5. **Water Motor / Mini DC Submersible Pump**
6. **External Pump Power Supply** (e.g., 5V 2A adapter, 4xAA battery pack, or 12V supply matching your motor)

---

## Hardware Pinout & Wiring

| Component | Module Pin | Arduino Pin | Notes |
| :--- | :--- | :--- | :--- |
| **Soil Moisture Sensor** | `VCC` | `5V` | Sensor power |
| **Soil Moisture Sensor** | `GND` | `GND` | Common ground |
| **Soil Moisture Sensor** | `AO` | `A0` | Analog moisture input (`0–1023`) |
| **DHT11 Module** | `VCC` (`+`) | `5V` | Sensor power |
| **DHT11 Module** | `GND` (`-`) | `GND` | Common ground |
| **DHT11 Module** | `DATA` (`OUT`) | `D2` | Digital temperature & humidity |
| **5V Relay Module** | `VCC` / `DC+` | `5V` | Relay coil power |
| **5V Relay Module** | `GND` / `DC-` | `GND` | Common ground |
| **5V Relay Module** | `IN` (or `IN1`) | `D7` | Controls Water Motor (ON when Moisture < Threshold) |
| **Built-in LED** | — | `D13` | Lights up when Water Motor is ON |

---

## Wiring Diagram

```text
  Arduino (Uno / Nano)                Sensors (5V)
  ┌──────────────────┐                ┌─────────────────────────┐
  │               5V ├────┬────┬─────►│ Soil Moisture VCC       │
  │                  │    │    └─────►│ DHT11 VCC (+)           │
  │              GND ├────┼──┬──┬────►│ Soil Moisture GND       │
  │                  │    │  │  └────►│ DHT11 GND (-)           │
  │               A0 │◄───┼──┼────────┤ Soil Moisture AO        │
  │               D2 │◄───┼──┼────────┤ DHT11 DATA              │
  │                  │    │  │        └─────────────────────────┘
  │                  │    │  │
  │                  │    │  │        5V Relay Module (SRD-05VDC-SL-C)
  │                  │    └──┼────────► VCC / DC+
  │                  │       └────────► GND / DC-
  │               D7 ├─────────────────► IN (or IN1)
  └──────────────────┘                │
                                      │  COM ◄── External Power (+)
                                      │  NO  ──► Water Motor (+)
                                      └─────────────────────────┘

  External Pump Power (-) ─────────────────────► Water Motor (-)
```

> **Relay & Motor Tips:**
> - Most 5V relay modules are **Active-LOW** (enabled by default). If your relay turns ON when the Serial Monitor says `Motor: OFF`, send `TRIG=HIGH` in the Serial Monitor to switch polarity and save it to EEPROM.
> - Never power the Water Motor directly from Arduino `5V` or digital pins — always switch the motor's **external power supply** through the relay's **`COM`** and **`NO`** (Normally Open) terminals.
> - If you have a **bare 4-pin DHT11** (not a 3-pin PCB module), add a `10 kΩ` pull-up resistor between `DATA` and `5V`.

---

## Uploading Firmware

1. Connect your Arduino via USB.
2. Double-click **`upload.bat`** (or run `.\upload.ps1` in PowerShell).

---

## Web Interface (USB Connected)

1. Connect your Arduino via USB.
2. Double-click **`start_dashboard.bat`** (or run `python web_dashboard\server.py`).
3. Open **`http://localhost:8080`** in your browser to view live Soil Moisture, Temperature, Humidity, History Graph, Manual/Auto Motor controls, EEPROM Thresholds, and Dry/Wet Calibration.
   *(If you need to re-upload firmware while the dashboard is open, click **Disconnect** in the top-right first so the COM port is released.)*

---

## Serial Monitor Controls (`9600` baud)

Open the Serial Monitor at **9600 baud** (line ending: **Newline** or **Both NL & CR**) to view live readings and send commands:

| Command | Action |
| :--- | :--- |
| `AUTO` | Switch to Automatic mode (default) |
| `ON` | Switch to Manual mode and turn Water Motor **ON** |
| `OFF` | Switch to Manual mode and turn Water Motor **OFF** |
| `TH=45` | Set Moisture Threshold (`5–95%`, Motor turns ON below this) & save |
| `HYST=5` | Set Hysteresis (`0–20%`, Motor turns OFF at `TH + HYST`) & save |
| `CALDRY` | Save current raw sensor value as `0%` (Dry) |
| `CALWET` | Save current raw sensor value as `100%` (Wet) |
| `TRIG=LOW` / `TRIG=HIGH` | Set Relay trigger polarity & save |
| `STATUS` | Print current settings and sensor reading |
| `HELP` | List all available commands |
