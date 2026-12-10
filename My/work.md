# How Radar GUI Works (`work.md`)

Guide to running **Radar GUI**, understanding what `app.py` does, and wiring the **ESP8266 + HC-SR04 + Servo Motor** hardware.

---

## 1. How to Wire the System

Connect the **HC-SR04 Ultrasonic Sensor** and **Servo Motor** to the **ESP8266** (NodeMCU 1.0 / Wemos D1 Mini / ESP-12) as shown below:

### Wiring Table

| Component | Wire / Pin | ESP8266 Pin | Notes |
|---|---|---|---|
| **Servo Motor** (SG90 / MG90S) | Red (`VCC`) | `VIN` / `5V` | For larger servos (e.g., MG995), use an external 5V supply and connect `GND` to ESP8266 `GND`. |
| **Servo Motor** | Brown / Black (`GND`) | `GND` | Common ground with ESP8266. |
| **Servo Motor** | Orange / Yellow (`SIG`) | **`D5` (`GPIO14`)** | PWM servo signal (`SERVO_PIN = 14`). |
| **HC-SR04 Ultrasonic** | `VCC` | `VIN` / `5V` | 5V power for sensor (or 3.3V if using HC-SR04P). |
| **HC-SR04 Ultrasonic** | `GND` | `GND` | Ground. |
| **HC-SR04 Ultrasonic** | `TRIG` | **`D6` (`GPIO12`)** | Trigger pulse (`TRIG_PIN = 12`). |
| **HC-SR04 Ultrasonic** | `ECHO` | **`D7` (`GPIO13`)** | Echo return (`ECHO_PIN = 13`). Use a 1kΩ + 2kΩ voltage divider to step 5V down to 3.3V. |

### Quick Wiring Diagram

```text
   ESP8266 (NodeMCU)           Servo Motor (SG90)
  +-------------------+       +------------------+
  |          VIN (5V) |------>| VCC (Red)        |
  |               GND |------>| GND (Brown)      |
  |       D5 (GPIO14) |------>| SIG (Orange)     |
  +-------------------+       +------------------+
        |
        |                      HC-SR04 Sensor
        |                     +------------------+
        +--- VIN (5V) ------->| VCC              |
        +--- GND ------------>| GND              |
        +--- D6 (GPIO12) ---->| TRIG             |
        +--- D7 (GPIO13) <----| ECHO (via 3.3V)  |
                              +------------------+
```

> **Physical Mount:** Attach the HC-SR04 sensor upright on top of the servo horn so the sensor rotates smoothly with the servo.

---

## 2. How to Run the System

### Step 1: Upload Code to ESP8266
1. Plug your ESP8266 into your PC via USB (e.g., `COM8`).
2. Open `arduino/Radar_ESP8266/Radar_ESP8266.ino` in the **Arduino IDE**.
3. Go to **Tools → Board → ESP8266 Boards → NodeMCU 1.0 (ESP-12E Module)** (or your ESP8266 board), and select your COM port under **Tools → Port**.
4. Click **Upload**.
5. **Important:** Close the Arduino IDE **Serial Monitor** after uploading—only one program can use the COM port at a time.

### Step 2: Launch Radar GUI (Desktop App)
You can start the app in either of two ways:

- **Option A — Double-click `Radar GUI.exe`** (Recommended)
  - Opens the standalone **Radar GUI** desktop window directly with no console window and no browser needed.
- **Option B — Run via Python**
  ```powershell
  cd C:\Users\FerroFy\Desktop\Radar
  python app.py
  ```

### Step 3: Connect & Scan
1. In **Radar GUI**, check the **COM Port** dropdown (click **↻ Scan** if you plugged in the Arduino after opening the app).
2. Keep **Baud Rate** at `9600` (matches `BAUD_RATE = 9600` in `Radar_Uno.ino`).
3. Click **Connect** to start live sweeping.
4. *(Optional)* Click **Simulate** in the top bar anytime to preview the radar interface without hardware connected.

---

## 3. What `app.py` Does

`app.py` is the Python desktop host and serial bridge that turns the web interface (`ui/index.html`, `ui/styles.css`, `ui/app.js`) into a native Windows application named **Radar GUI**.

### Key Components in `app.py`

1. **Native Desktop Window (`main`)**
   - Sets a Windows AppUserModelID (`FerroFy.RadarGUI.1`) so the taskbar uses the **Radar GUI** identity and custom icon (`assets/radar_icon.ico`).
   - Calls `webview.create_window(...)` and `webview.start(...)` from `pywebview` (backed by Windows Edge WebView2) to open `ui/index.html` in a standalone `1240×780` window instead of an external web browser.
   - Exposes the `RadarAPI` class to JavaScript via `window.pywebview.api`.
   - Cleanly disconnects the serial port when the window closes (`window.events.closed`).

2. **COM Port Discovery (`RadarAPI.list_ports`)**
   - Uses `serial.tools.list_ports.comports()` to list connected USB/serial devices.
   - Flags likely Arduino/USB-serial adapters (`arduino`, `ch340`, `cp210`, `ftdi`, `usb serial`, `uno`) so the UI auto-selects your Arduino port.

3. **Serial Connection & Background Reader (`RadarAPI.connect`, `disconnect`, `_read_loop`)**
   - Opens the chosen COM port at the selected baud rate (`9600` by default) and clears stale input bytes.
   - Spawns a background daemon thread (`_read_loop`) that continuously reads incoming serial packets from the Arduino without freezing the UI.
   - Handles both newline-delimited data (e.g., `90,34.5\n`) and classic dot-terminated radar packets (e.g., `90,34.`).
   - `_parse_and_emit` validates each `angle,distance` pair (`0°` to `180°`) and pushes it directly into the UI via `window.onSerialReading(angle, distance)`.

4. **Two-Way Servo Commands (`RadarAPI.send_command`)**
   - Sends control commands from the UI back to the Arduino over serial:
     - `PAUSE` / `RESUME`
     - `SPEED:SLOW`, `SPEED:NORMAL`, `SPEED:FAST`
     - `RANGE:15,165` or `RANGE:0,180`
     - `ANGLE:<deg>` (when clicking on the radar scope or dragging the Manual Aim slider)

5. **Desktop Utilities (`save_snapshot`, `open_sketch`, `open_folder`)**
   - `save_snapshot`: Decodes the radar canvas PNG and saves it to `snapshots/radar-YYYYMMDD-HHMMSS.png`.
   - `open_sketch` / `open_folder`: Opens `Radar_Uno.ino` or the `Radar` folder directly in Windows from the Wiring Guide modal.
