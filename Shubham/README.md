# Smart Soil Moisture & Plant Irrigation System (Arduino UNO + Web Dashboard)

An automated plant watering and environment monitoring project built for **Arduino UNO** with a **Soil Moisture Sensor**, **DHT11 Temperature & Humidity Sensor**, and a **Mini DC Motor Pump**, controlled from a live **Web Interface**.

---

## Project Structure

```text
Soil_Moisture/
├── README.md                              # Complete wiring guide, setup & usage
├── upload.bat                             # One-click firmware compile & upload (Windows)
├── upload.ps1                             # PowerShell uploader using Arduino CLI
├── start_dashboard.bat                    # Starts the web server and opens the dashboard
├── arduino/
│   └── Soil_Moisture_Firmware/
│       ├── Soil_Moisture_Firmware.ino     # Main Arduino UNO sketch (EEPROM + Auto/Manual + JSON Serial)
│       └── dht11.h                        # Built-in DHT11 driver (no external libraries needed)
└── web/
    ├── server.py                          # Python web server & Arduino serial bridge (pyserial)
    └── public/
        ├── index.html                     # Live web dashboard
        ├── styles.css                     # Dashboard styling
        └── app.js                         # Live gauges, pump controls, calibration & chart
```

---

## Components Required

1. **Arduino UNO** (with USB-A to USB-B / data cable)
2. **Soil Moisture Sensor** (Capacitive v1.2/v2.0 or Resistive module with `AO` pin)
3. **DHT11 Temperature & Humidity Sensor** (3-pin PCB module, or 4-pin bare sensor + `10 kΩ` pull-up resistor)
4. **Mini DC Motor Pump** (3V–6V submersible pump)
5. **Pump Driver** (choose **one**):
   - **Option A (Easiest):** 1-Channel 5V Relay Module
   - **Option B (Compact):** NPN Transistor (`2N2222` or `TIP122`) + `1 kΩ` resistor + `1N4007` flyback diode
6. **External 5V–6V Power Supply** for the pump (e.g., 4x AA battery pack or separate 5V USB power adapter)
7. Breadboard & jumper wires

---

## Hardware Wiring Guide

> **IMPORTANT SAFETY NOTE:**  
> Never connect the Mini DC Motor Pump directly to Arduino pin `D7` or power it from the Arduino `5V` pin while plugged into your PC's USB port. A DC pump draws high current spikes that can damage the Arduino pin or cause the USB port to brown out (`Unknown USB Device / Device Descriptor Request Failed`). Always power the pump from an **external 5V–6V supply** and connect **all Grounds (`GND`) together**.

### Pinout Summary (Arduino UNO)

| Component | Module Pin | Arduino UNO Pin | Notes |
| :--- | :--- | :--- | :--- |
| **Soil Moisture Sensor** | `VCC` | `5V` | Works at 5V (or 3.3V) |
| **Soil Moisture Sensor** | `GND` | `GND` | Common ground |
| **Soil Moisture Sensor** | `AO` (Analog Out) | `A0` | Leave `DO` unconnected |
| **DHT11 Sensor** | `VCC` (`+`) | `5V` | Power |
| **DHT11 Sensor** | `GND` (`-`) | `GND` | Common ground |
| **DHT11 Sensor** | `DATA` (`OUT`) | `D2` | If using a bare 4-pin DHT11, add a `10 kΩ` resistor between `DATA` and `5V` |
| **Relay / Pump Driver** | `IN` (Signal) | `D7` | Controls pump ON/OFF |
| **Built-in Status LED** | — | `D13` (`LED_BUILTIN`) | Lights up whenever the pump is ON |

---

### Option A: Wiring with a 5V 1-Channel Relay Module (Recommended)

```text
  Arduino UNO                         Sensors
  ┌──────────┐                        ┌──────────────────────┐
  │       5V ├───────────────────────►│ Soil Moisture VCC    │
  │          ├───────────────────────►│ DHT11 VCC            │
  │      GND ├──────┬────────────────►│ Soil Moisture GND    │
  │          │      ├────────────────►│ DHT11 GND            │
  │       A0 │◄─────┼─────────────────┤ Soil Moisture AO     │
  │       D2 │◄─────┼─────────────────┤ DHT11 DATA           │
  │          │      │                 └──────────────────────┘
  │          │      │
  │          │      │                 5V Relay Module
  │          │      │                 ┌──────────────────────┐
  │       D7 ├──────┼────────────────►│ IN                   │
  │          │      ├────────────────►│ GND                  │
  └──────────┘      │   Ext 5V (+) ──►│ VCC                  │
                    │                 │                      │
                    │   Ext 5V (+) ──►│ COM                  │
                    │                 │ NO ────► Pump (+)    │
                    │                 └──────────────────────┘
                    │
                    └── Ext 5V (-) ────────────► Pump (-)
```

> **Relay Polarity Note:**  
> Many 5V relay modules are **Active-LOW** (pump turns ON when `D7` is `LOW`).  
> By default, `Soil_Moisture_Firmware.ino` sets:
> ```cpp
> const bool PUMP_ACTIVE_HIGH = true;
> ```
> If your relay turns **ON** when the dashboard says **OFF** (and vice versa), change that line to `false` and re-upload!

---

### Option B: Wiring with NPN Transistor (`2N2222` / `TIP122`) + Flyback Diode

```text
  Arduino D7 ────[ 1 kΩ Resistor ]────► Base (B) of 2N2222 / TIP122
  Arduino GND ─────────────────────────► Emitter (E) ◄──── External 5V (-)

  External 5V (+) ──┬──────────────────► Pump (+) [Red]
                    │
                   ─┴─ 1N4007 Diode (Stripe / Cathode toward External 5V +)
                   ─┬─
                    │
  Collector (C) ────┴──────────────────► Pump (-) [Black]
```

*(With Option B, keep `PUMP_ACTIVE_HIGH = true` in `Soil_Moisture_Firmware.ino`.)*

---

## Uploading the Firmware to Arduino UNO

### Method 1: One-Click Upload Script
1. Connect your Arduino UNO to your PC using a **data-capable USB cable**.
2. *(Tip)* If the pump/sensors are connected and Windows shows a USB error, temporarily unplug the `5V` wire from the UNO while uploading.
3. Double-click **`upload.bat`** (or run `.\upload.ps1` in PowerShell).
   - It automatically compiles `arduino/Soil_Moisture_Firmware/Soil_Moisture_Firmware.ino` and flashes it to the detected Arduino UNO COM port.

### Method 2: Arduino IDE
1. Open `arduino/Soil_Moisture_Firmware/Soil_Moisture_Firmware.ino` in **Arduino IDE**.
2. Select **Tools -> Board -> Arduino UNO**.
3. Select **Tools -> Port -> COMx (Arduino UNO)**.
4. Click **Upload**. No external libraries need to be installed—the DHT11 driver is included in `dht11.h`.

---

## Running the Web Interface

1. Double-click **`start_dashboard.bat`** (or run `python web\server.py` in a terminal).
2. Open your browser to **`http://127.0.0.1:8000`**.
3. In the top bar:
   - Select your Arduino COM port (or leave on **Auto-detect COM**) and click **Connect**.
   - Or click **Demo Mode** to preview and test the live dashboard without hardware plugged in.

### Dashboard Features
- **Live Soil Moisture Gauge:** Displays moisture `%` and raw ADC (`0–1023`), color-coded by status.
- **DHT11 Readout:** Live Temperature (`°C` and `°F`) and Air Humidity (`%`).
- **Auto & Manual Modes:**
  - **Auto Mode:** Automatically turns the pump ON when soil moisture drops below your threshold, and turns OFF at `threshold + 5%` (hysteresis prevents rapid switching).
  - **Manual Mode:** Turn the Mini DC Pump ON or OFF directly from the web UI.
- **Calibration & EEPROM Persistence:** Adjust your moisture threshold (`10%–85%`) and Dry/Wet ADC calibration values directly from the browser—saved permanently in the Arduino UNO's EEPROM.
- **Live History Chart & Activity Log:** Tracks moisture, humidity, temperature, and pump run periods in real time.

---

## Troubleshooting

- **Windows shows `Unknown USB Device (Device Descriptor Request Failed)` / No COM port found:**
  1. Unplug any wires from Arduino `5V` and `VIN` (especially the DC pump) and plug the UNO in by itself.
  2. Try a different USB port on your PC (avoid unpowered USB hubs) or swap the USB cable (some cables are charge-only).
  3. If your UNO is a clone using a **CH340** USB-to-serial chip, ensure the CH340 driver is installed and check **Device Manager -> Ports (COM & LPT)**.
- **DHT11 shows `Check DHT11 Pin D2`:**
  - Verify `VCC` -> `5V`, `GND` -> `GND`, and `DATA` -> `D2`. Bare 4-pin DHT11 sensors require a `10 kΩ` pull-up resistor between `VCC` and `DATA`.
- **Soil Moisture reads inverted (100% in dry air, 0% in water):**
  - Use the **Threshold & Calibration** card in the web dashboard to swap/capture your **Dry (0%)** and **Wet (100%)** ADC values and click **Apply Cal**.
