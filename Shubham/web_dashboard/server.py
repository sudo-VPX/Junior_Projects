"""Local Web Dashboard & Serial Bridge for Arduino Smart Irrigation."""

import argparse
import json
import os
import threading
import time
from collections import deque
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import serial
import serial.tools.list_ports

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
INDEX_HTML = os.path.join(BASE_DIR, "index.html")


def detect_arduino_port():
    ports = list(serial.tools.list_ports.comports())
    for p in ports:
        desc = f"{p.device} {p.description} {p.hwid}".upper()
        if any(k in desc for k in ("ARDUINO", "FTDI", "VID_0403", "CH340", "CP210", "USB SERIAL")):
            return p.device
    return ports[0].device if ports else ""


class ArduinoBridge:
    def __init__(self, port="", baud=9600):
        self.lock = threading.Lock()
        self.desired_port = port
        self.baud = baud
        self.ser = None
        self.connected = False
        self.active_port = ""
        self.last_error = ""
        self.auto_reconnect = True

        self.state = {
            "board": "Arduino",
            "adcMax": 1023,
            "moisture": 0,
            "moistureRaw": 0,
            "temp": 0.0,
            "humidity": 0.0,
            "dhtOk": False,
            "pump": False,
            "mode": "auto",
            "threshold": 40,
            "hysteresis": 5,
            "dryRaw": 900,
            "wetRaw": 350,
            "activeLow": True,
        }
        self.history = deque(maxlen=60)
        self.events = deque(maxlen=20)
        self._stop = False
        self._thread = threading.Thread(target=self._run, daemon=True)
        self._thread.start()

    def add_event(self, msg, level="info"):
        ts = time.strftime("%H:%M:%S")
        self.events.appendleft({"time": ts, "msg": msg, "level": level})

    def _open_port(self, port_name):
        if not port_name:
            self.last_error = "No COM port detected"
            return False
        try:
            ser = serial.Serial(port_name, self.baud, timeout=0.5)
            # Arduino resets on DTR open; give bootloader ~1.8s
            time.sleep(1.8)
            ser.reset_input_buffer()
            with self.lock:
                self.ser = ser
                self.connected = True
                self.active_port = port_name
                self.last_error = ""
                self.add_event(f"Connected to {port_name} @ {self.baud} baud", "ok")
            ser.write(b"STATUS\n")
            return True
        except Exception as exc:
            with self.lock:
                self.connected = False
                self.active_port = ""
                self.last_error = str(exc)
            return False

    def disconnect(self):
        with self.lock:
            self.auto_reconnect = False
            if self.ser:
                try:
                    self.ser.close()
                except Exception:
                    pass
                self.ser = None
            if self.connected:
                self.add_event(f"Disconnected from {self.active_port}", "warn")
            self.connected = False
            self.active_port = ""

    def connect(self, port_name=""):
        self.disconnect()
        with self.lock:
            if port_name:
                self.desired_port = port_name
            self.auto_reconnect = True
        target = port_name or self.desired_port or detect_arduino_port()
        return self._open_port(target)

    def send_command(self, cmd):
        cmd = cmd.strip()
        if not cmd:
            return False, "Empty command"
        with self.lock:
            if not self.connected or not self.ser:
                return False, "Arduino is not connected"
            try:
                self.ser.write((cmd + "\n").encode("ascii", errors="ignore"))
                return True, "Sent"
            except Exception as exc:
                self.last_error = str(exc)
                return False, str(exc)

    def get_snapshot(self):
        with self.lock:
            return {
                "connected": self.connected,
                "port": self.active_port or self.desired_port,
                "baud": self.baud,
                "error": self.last_error,
                "state": dict(self.state),
                "history": list(self.history),
                "events": list(self.events),
            }

    def _run(self):
        while not self._stop:
            ser = None
            with self.lock:
                ser = self.ser
                should_connect = (not self.connected) and self.auto_reconnect
                target = self.desired_port or detect_arduino_port()

            if should_connect:
                if target:
                    self._open_port(target)
                else:
                    with self.lock:
                        self.last_error = "Waiting for Arduino USB connection..."
                time.sleep(1.5)
                continue

            if not ser:
                time.sleep(0.3)
                continue

            try:
                raw_line = ser.readline()
                if not raw_line:
                    continue
                line = raw_line.decode("utf-8", errors="ignore").strip()
                if not line.startswith("{"):
                    continue
                data = json.loads(line)
                with self.lock:
                    if "event" in data:
                        self.add_event(data["event"], data.get("level", "info"))
                    elif "moisture" in data:
                        self.state.update(data)
                        self.history.append({
                            "t": time.strftime("%H:%M:%S"),
                            "m": data.get("moisture", 0),
                            "temp": data.get("temp", 0),
                            "h": data.get("humidity", 0),
                            "p": 1 if data.get("pump") else 0,
                        })
            except json.JSONDecodeError:
                continue
            except Exception as exc:
                with self.lock:
                    self.last_error = str(exc)
                    self.connected = False
                    if self.ser:
                        try:
                            self.ser.close()
                        except Exception:
                            pass
                        self.ser = None
                    self.add_event(f"Serial link lost: {exc}", "warn")
                time.sleep(1.0)


BRIDGE = None


class DashboardHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        return

    def _send_json(self, obj, status=HTTPStatus.OK):
        body = json.dumps(obj).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _read_json(self):
        length = int(self.headers.get("Content-Length", "0"))
        if length <= 0:
            return {}
        raw = self.rfile.read(length).decode("utf-8", errors="ignore")
        return json.loads(raw) if raw else {}

    def do_GET(self):
        if self.path == "/" or self.path.startswith("/index.html"):
            with open(INDEX_HTML, "rb") as f:
                data = f.read()
            self.send_response(HTTPStatus.OK)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
        elif self.path == "/api/state":
            self._send_json(BRIDGE.get_snapshot())
        elif self.path == "/api/ports":
            ports = [
                {"device": p.device, "description": p.description}
                for p in serial.tools.list_ports.comports()
            ]
            self._send_json({"ports": ports})
        else:
            self.send_error(HTTPStatus.NOT_FOUND)

    def do_POST(self):
        try:
            payload = self._read_json()
        except Exception:
            self._send_json({"ok": False, "error": "Invalid JSON"}, HTTPStatus.BAD_REQUEST)
            return

        if self.path == "/api/cmd":
            cmds = payload.get("cmds")
            if cmds is None and "cmd" in payload:
                cmds = [payload["cmd"]]
            if not cmds:
                self._send_json({"ok": False, "error": "Missing cmd"}, HTTPStatus.BAD_REQUEST)
                return
            for c in cmds:
                ok, msg = BRIDGE.send_command(str(c))
                if not ok:
                    self._send_json({"ok": False, "error": msg}, HTTPStatus.SERVICE_UNAVAILABLE)
                    return
                time.sleep(0.05)
            self._send_json({"ok": True})
        elif self.path == "/api/connect":
            ok = BRIDGE.connect(payload.get("port", ""))
            self._send_json({"ok": ok, "snapshot": BRIDGE.get_snapshot()})
        elif self.path == "/api/disconnect":
            BRIDGE.disconnect()
            self._send_json({"ok": True})
        else:
            self.send_error(HTTPStatus.NOT_FOUND)


def main():
    global BRIDGE
    parser = argparse.ArgumentParser(description="Arduino Smart Irrigation Web Dashboard")
    parser.add_argument("--port", default="", help="Serial COM port (auto-detected if omitted)")
    parser.add_argument("--baud", type=int, default=9600, help="Serial baud rate (default 9600)")
    parser.add_argument("--http-port", type=int, default=8080, help="Web UI HTTP port (default 8080)")
    args = parser.parse_args()

    BRIDGE = ArduinoBridge(port=args.port, baud=args.baud)
    server = ThreadingHTTPServer(("127.0.0.1", args.http_port), DashboardHandler)
    print(f"Arduino Irrigation Web Dashboard running at http://localhost:{args.http_port}")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        BRIDGE.disconnect()
        server.server_close()


if __name__ == "__main__":
    main()
