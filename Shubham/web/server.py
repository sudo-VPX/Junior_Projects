#!/usr/bin/env python3
"""
Smart Soil Moisture Web Server & Arduino Serial Bridge.
Uses Python standard library + pyserial (no external web frameworks required).
"""

import argparse
import json
import mimetypes
import os
import threading
import time
from collections import deque
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse

try:
    import serial
    import serial.tools.list_ports
except ImportError as exc:
    raise SystemExit(
        "pyserial is required. Install it with: python -m pip install pyserial"
    ) from exc


BASE_DIR = os.path.dirname(os.path.abspath(__file__))
PUBLIC_DIR = os.path.join(BASE_DIR, "public")


def now_label() -> str:
    return datetime.now().strftime("%H:%M:%S")


def list_serial_ports():
    ports = []
    for p in serial.tools.list_ports.comports():
        ports.append(
            {
                "device": p.device,
                "description": p.description or p.device,
                "hwid": p.hwid or "",
            }
        )
    return ports


def pick_best_port(ports):
    keywords = ("arduino", "uno", "ch340", "cp210", "ftdi", "usb-serial", "usb serial")
    for p in ports:
        text = f"{p['description']} {p['hwid']}".lower()
        if any(k in text for k in keywords):
            return p["device"]
    return ports[0]["device"] if ports else None


class IrrigationController:
    def __init__(self, baudrate: int = 9600, demo_mode: bool = False):
        self.baudrate = baudrate
        self.lock = threading.Lock()
        self.serial_conn = None
        self.port_name = None
        self.connected = False
        self.demo_mode = demo_mode
        self.last_error = None
        self._stop_event = threading.Event()

        self.telemetry = {
            "moisture": 0,
            "moistureRaw": 0,
            "temp": 0.0,
            "humidity": 0.0,
            "dhtOk": False,
            "pump": False,
            "mode": "auto",
            "threshold": 35,
            "dryRaw": 950,
            "wetRaw": 320,
            "uptime": 0,
        }
        self.history = deque(maxlen=120)
        self.events = deque(maxlen=50)
        self._sim_moisture = 48.0
        self._sim_temp = 25.4
        self._sim_humidity = 56.0
        self._sim_start = time.time()
        self._last_pump_state = None

        if self.demo_mode:
            self._add_event("Demo simulator enabled (no hardware connected)")

    def _add_event(self, message: str, level: str = "info"):
        self.events.appendleft(
            {"time": now_label(), "message": message, "level": level}
        )

    def start(self, initial_port: str | None = None):
        if not self.demo_mode:
            if initial_port:
                self.connect(initial_port)
            else:
                ports = list_serial_ports()
                best = pick_best_port(ports)
                if best:
                    self.connect(best)
                else:
                    self._add_event(
                        "No Arduino serial port detected. Plug in UNO or enable Demo Mode.",
                        "warn",
                    )

        t_reader = threading.Thread(target=self._serial_loop, daemon=True)
        t_demo = threading.Thread(target=self._demo_loop, daemon=True)
        t_reader.start()
        t_demo.start()

    def stop(self):
        self._stop_event.set()
        self.disconnect()

    def connect(self, port: str | None = None):
        with self.lock:
            self._close_serial_unlocked()
            if not port or port.lower() == "auto":
                ports = list_serial_ports()
                port = pick_best_port(ports)
                if not port:
                    self.last_error = "No serial ports found."
                    return False, self.last_error

            try:
                conn = serial.Serial(port, self.baudrate, timeout=1.0)
                # Arduino UNO resets on serial open; wait briefly for bootloader
                time.sleep(1.8)
                conn.reset_input_buffer()
                self.serial_conn = conn
                self.port_name = port
                self.connected = True
                self.demo_mode = False
                self.last_error = None
                self._last_pump_state = None
                self._add_event(f"Connected to Arduino on {port}", "success")
                return True, f"Connected to {port}"
            except Exception as exc:
                self.serial_conn = None
                self.port_name = None
                self.connected = False
                self.last_error = str(exc)
                self._add_event(f"Failed to connect to {port}: {exc}", "error")
                return False, self.last_error

    def disconnect(self):
        with self.lock:
            was_connected = self.connected
            old_port = self.port_name
            self._close_serial_unlocked()
            if was_connected:
                self._add_event(f"Disconnected from {old_port}", "warn")

    def _close_serial_unlocked(self):
        if self.serial_conn is not None:
            try:
                self.serial_conn.close()
            except Exception:
                pass
        self.serial_conn = None
        self.port_name = None
        self.connected = False

    def set_demo_mode(self, enabled: bool):
        with self.lock:
            if enabled:
                self._close_serial_unlocked()
                self.demo_mode = True
                self.last_error = None
                self._sim_start = time.time()
                self._add_event("Demo simulator enabled", "info")
            else:
                self.demo_mode = False
                self._add_event("Demo simulator disabled", "info")

    def send_command(self, cmd: str):
        cmd = (cmd or "").strip()
        if not cmd:
            return False, "Empty command"

        with self.lock:
            if self.demo_mode:
                self._handle_demo_command_unlocked(cmd)
                return True, f"Simulated command: {cmd}"

            if not self.connected or self.serial_conn is None:
                return False, "Arduino not connected"

            try:
                self.serial_conn.write((cmd + "\n").encode("utf-8"))
                self.serial_conn.flush()
                self._add_event(f"Sent command: {cmd}", "info")
                return True, f"Sent {cmd}"
            except Exception as exc:
                self.last_error = str(exc)
                self._close_serial_unlocked()
                self._add_event(f"Serial write error: {exc}", "error")
                return False, str(exc)

    def _record_telemetry_unlocked(self, data: dict):
        self.telemetry.update(data)
        point = {
            "time": now_label(),
            "moisture": self.telemetry.get("moisture", 0),
            "temp": self.telemetry.get("temp", 0.0),
            "humidity": self.telemetry.get("humidity", 0.0),
            "pump": bool(self.telemetry.get("pump", False)),
        }
        self.history.append(point)

        pump_now = bool(self.telemetry.get("pump", False))
        if self._last_pump_state is not None and pump_now != self._last_pump_state:
            state_txt = "ON" if pump_now else "OFF"
            self._add_event(
                f"Pump turned {state_txt} (Moisture: {self.telemetry.get('moisture')}%)",
                "success" if pump_now else "info",
            )
        self._last_pump_state = pump_now

    def _serial_loop(self):
        while not self._stop_event.is_set():
            conn = None
            with self.lock:
                if self.connected and self.serial_conn is not None and not self.demo_mode:
                    conn = self.serial_conn

            if conn is None:
                time.sleep(0.25)
                continue

            try:
                raw_line = conn.readline()
                if not raw_line:
                    continue
                line = raw_line.decode("utf-8", errors="ignore").strip()
                if not line.startswith("{"):
                    continue
                payload = json.loads(line)
                with self.lock:
                    self._record_telemetry_unlocked(payload)
            except json.JSONDecodeError:
                continue
            except Exception as exc:
                with self.lock:
                    self.last_error = str(exc)
                    self._close_serial_unlocked()
                    self._add_event(f"Serial connection lost: {exc}", "error")
                time.sleep(0.5)

    def _handle_demo_command_unlocked(self, cmd: str):
        upper = cmd.upper()
        if upper == "MODE:AUTO":
            self.telemetry["mode"] = "auto"
            self._add_event("Demo: switched to AUTO mode", "info")
        elif upper == "MODE:MANUAL":
            self.telemetry["mode"] = "manual"
            self._add_event("Demo: switched to MANUAL mode", "info")
        elif upper == "PUMP:ON":
            self.telemetry["mode"] = "manual"
            self.telemetry["pump"] = True
            self._add_event("Demo: pump turned ON manually", "success")
        elif upper == "PUMP:OFF":
            self.telemetry["mode"] = "manual"
            self.telemetry["pump"] = False
            self._add_event("Demo: pump turned OFF manually", "info")
        elif upper.startswith("THRESH:"):
            try:
                val = max(0, min(100, int(cmd.split(":", 1)[1])))
                self.telemetry["threshold"] = val
                self._add_event(f"Demo: threshold set to {val}%", "info")
            except ValueError:
                pass
        elif upper.startswith("CAL:"):
            try:
                parts = cmd.split(":", 1)[1].split(",")
                dry_v = max(0, min(1023, int(parts[0])))
                wet_v = max(0, min(1023, int(parts[1])))
                if dry_v != wet_v:
                    self.telemetry["dryRaw"] = dry_v
                    self.telemetry["wetRaw"] = wet_v
                    self._add_event(f"Demo: calibrated Dry={dry_v}, Wet={wet_v}", "info")
            except (ValueError, IndexError):
                pass

    def _demo_loop(self):
        tick = 0
        while not self._stop_event.is_set():
            time.sleep(1.0)
            with self.lock:
                if not self.demo_mode:
                    continue
                tick += 1
                if self.telemetry["pump"]:
                    self._sim_moisture = min(85.0, self._sim_moisture + 2.8)
                else:
                    self._sim_moisture = max(12.0, self._sim_moisture - 0.9)

                if self.telemetry["mode"] == "auto":
                    thresh = self.telemetry["threshold"]
                    if not self.telemetry["pump"] and self._sim_moisture < thresh:
                        self.telemetry["pump"] = True
                    elif self.telemetry["pump"] and self._sim_moisture >= thresh + 5:
                        self.telemetry["pump"] = False

                self._sim_temp = round(25.2 + 0.6 * ((tick % 20) / 20.0), 1)
                self._sim_humidity = round(55.0 + 3.0 * (((tick + 7) % 16) / 16.0), 1)

                dry_v = self.telemetry["dryRaw"]
                wet_v = self.telemetry["wetRaw"]
                moisture_pct = int(round(self._sim_moisture))
                raw_val = int(round(dry_v + (wet_v - dry_v) * (moisture_pct / 100.0)))

                self._record_telemetry_unlocked(
                    {
                        "moisture": moisture_pct,
                        "moistureRaw": raw_val,
                        "temp": self._sim_temp,
                        "humidity": self._sim_humidity,
                        "dhtOk": True,
                        "pump": self.telemetry["pump"],
                        "mode": self.telemetry["mode"],
                        "threshold": self.telemetry["threshold"],
                        "dryRaw": dry_v,
                        "wetRaw": wet_v,
                        "uptime": int(time.time() - self._sim_start),
                    }
                )

    def get_state(self):
        ports = list_serial_ports()
        with self.lock:
            return {
                "connected": self.connected,
                "port": self.port_name,
                "demo": self.demo_mode,
                "error": self.last_error,
                "ports": ports,
                "telemetry": dict(self.telemetry),
                "history": list(self.history),
                "events": list(self.events),
            }


def make_handler(controller: IrrigationController):
    class DashboardHandler(BaseHTTPRequestHandler):
        def log_message(self, format, *args):
            # Keep terminal output clean
            return

        def _send_json(self, status: int, data: dict):
            body = json.dumps(data).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def _read_json_body(self) -> dict:
            length = int(self.headers.get("Content-Length", "0") or 0)
            if length <= 0:
                return {}
            raw = self.rfile.read(length)
            try:
                return json.loads(raw.decode("utf-8"))
            except json.JSONDecodeError:
                return {}

        def do_GET(self):
            parsed = urlparse(self.path)
            path = parsed.path

            if path == "/api/state":
                self._send_json(200, controller.get_state())
                return
            if path == "/api/ports":
                self._send_json(200, {"ports": list_serial_ports()})
                return

            rel = "index.html" if path in ("", "/") else path.lstrip("/")
            safe_path = os.path.normpath(os.path.join(PUBLIC_DIR, rel))
            if not safe_path.startswith(PUBLIC_DIR) or not os.path.isfile(safe_path):
                self.send_error(404, "Not Found")
                return

            mime, _ = mimetypes.guess_type(safe_path)
            with open(safe_path, "rb") as f:
                content = f.read()
            self.send_response(200)
            self.send_header("Content-Type", mime or "application/octet-stream")
            self.send_header("Content-Length", str(len(content)))
            self.end_headers()
            self.wfile.write(content)

        def do_POST(self):
            parsed = urlparse(self.path)
            path = parsed.path
            body = self._read_json_body()

            if path == "/api/connect":
                ok, msg = controller.connect(body.get("port"))
                self._send_json(200 if ok else 400, {"ok": ok, "message": msg})
                return

            if path == "/api/disconnect":
                controller.disconnect()
                self._send_json(200, {"ok": True, "message": "Disconnected"})
                return

            if path == "/api/demo":
                controller.set_demo_mode(bool(body.get("enabled", True)))
                self._send_json(200, {"ok": True, "demo": controller.demo_mode})
                return

            if path == "/api/command":
                ok, msg = controller.send_command(body.get("cmd", ""))
                self._send_json(200 if ok else 400, {"ok": ok, "message": msg})
                return

            self.send_error(404, "Not Found")

    return DashboardHandler


def main():
    parser = argparse.ArgumentParser(description="Soil Moisture Web Dashboard Server")
    parser.add_argument("--host", default="127.0.0.1", help="Bind host (default 127.0.0.1)")
    parser.add_argument("--port", type=int, default=8000, help="HTTP port (default 8000)")
    parser.add_argument("--serial-port", default=None, help="Arduino COM port (e.g. COM3)")
    parser.add_argument("--baud", type=int, default=9600, help="Serial baud rate (default 9600)")
    parser.add_argument("--demo", action="store_true", help="Start in Demo simulator mode")
    args = parser.parse_args()

    controller = IrrigationController(baudrate=args.baud, demo_mode=args.demo)
    controller.start(initial_port=args.serial_port)

    server = ThreadingHTTPServer((args.host, args.port), make_handler(controller))
    print(f"Smart Soil Moisture Dashboard running at http://{args.host}:{args.port}")
    print("Press Ctrl+C to stop.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nShutting down...")
    finally:
        controller.stop()
        server.server_close()


if __name__ == "__main__":
    main()
