import http.server
import json
import os
import sys
import threading
import time
import urllib.parse
import webbrowser
import serial
import serial.tools.list_ports

PREFERRED_PORT = "COM8"
BAUD = 115200
HTTP_PORT = 8080
BASE_DIR = os.path.dirname(os.path.abspath(__file__))

lock = threading.Lock()
ser = None
active_port = None
last_ok_time = 0.0


def disconnected_payload(reason="ESP8266 disconnected (waiting for USB...)"):
    return json.dumps({
        "usb_ok": False,
        "mode": "DISARMED",
        "dist": -1.0,
        "gas": 0,
        "warmup": 0,
        "warn": 0,
        "dht": False,
        "temp": 0.0,
        "hum": 0.0,
        "lcd": "None",
        "lcd1": "USB Disconnected",
        "lcd2": "Plug in ESP8266 ",
        "grn": False,
        "red": False,
        "buz": False,
        "event": reason,
    })


latest_json = disconnected_payload("Connecting to ESP8266...")


def find_esp_port():
    ports = list(serial.tools.list_ports.comports())
    for p in ports:
        if p.device.upper() == PREFERRED_PORT:
            return p.device
    for p in ports:
        desc = (p.description or "").upper()
        hwid = (p.hwid or "").upper()
        if any(k in desc or k in hwid for k in ("USB", "FTDI", "0403", "CH340", "1A86", "CP210", "10C4")):
            return p.device
    return ports[0].device if ports else None


def close_serial_locked():
    global ser, active_port
    if ser is not None:
        try:
            ser.close()
        except Exception:
            pass
    ser = None
    active_port = None


def open_serial_locked():
    global ser, active_port
    port = find_esp_port()
    if not port:
        raise serial.SerialException("No USB Serial port detected")
    s = serial.Serial()
    s.port = port
    s.baudrate = BAUD
    s.timeout = 0.2
    s.dtr = False
    s.rts = False
    s.open()
    time.sleep(0.25)
    s.reset_input_buffer()
    ser = s
    active_port = port


def fetch_json_locked():
    global latest_json, last_ok_time
    ser.write(b"\nJSON\n")
    ser.flush()
    deadline = time.time() + 0.5
    while time.time() < deadline:
        line = ser.readline().decode("utf-8", "replace").strip()
        if line.startswith("{") and line.endswith("}"):
            data = json.loads(line)
            data["usb_ok"] = True
            data["port"] = active_port
            latest_json = json.dumps(data)
            last_ok_time = time.time()
            return True
    return False


def poll_loop():
    global latest_json
    while True:
        try:
            with lock:
                if ser is None or not ser.is_open:
                    open_serial_locked()
                ok = fetch_json_locked()
                if not ok and (time.time() - last_ok_time > 2.5):
                    latest_json = disconnected_payload("ESP8266 not responding on " + str(active_port))
        except Exception as e:
            with lock:
                close_serial_locked()
                latest_json = disconnected_payload("ESP8266 disconnected (" + str(e).split(":")[0] + ")")
            time.sleep(0.8)
        time.sleep(0.35)


class ReusableServer(http.server.ThreadingHTTPServer):
    allow_reuse_address = True


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        pass

    def _send(self, code, ctype, body):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body if isinstance(body, bytes) else body.encode("utf-8"))

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path in ("/", "/index.html"):
            with open(os.path.join(BASE_DIR, "index.html"), "rb") as f:
                self._send(200, "text/html; charset=utf-8", f.read())
        elif parsed.path == "/api/status":
            self._send(200, "application/json", latest_json)
        else:
            self._send(404, "text/plain", "Not found")

    def do_POST(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path == "/api/pin":
            qs = urllib.parse.parse_qs(parsed.query)
            code = (qs.get("code") or [""])[0].strip()
            msg = "ESP8266 disconnected"
            try:
                with lock:
                    if ser is None or not ser.is_open:
                        open_serial_locked()
                    ser.reset_input_buffer()
                    ser.write(("\nPIN:" + code + "\n").encode("utf-8"))
                    ser.flush()
                    msg = "Sent"
                    deadline = time.time() + 1.0
                    while time.time() < deadline:
                        line = ser.readline().decode("utf-8", "replace").strip()
                        if line and not line.startswith("{") and not line.startswith("[LOG]"):
                            msg = line
                            if not line.startswith("[STATE]"):
                                break
                    fetch_json_locked()
            except Exception as e:
                with lock:
                    close_serial_locked()
                msg = "USB Disconnected: " + str(e)
            print(f"[POST /api/pin] code={code} -> {msg}", flush=True)
            self._send(200, "application/json", json.dumps({"message": msg}))
        else:
            self._send(404, "text/plain", "Not found")


if __name__ == "__main__":
    t = threading.Thread(target=poll_loop, daemon=True)
    t.start()
    url = f"http://localhost:{HTTP_PORT}"
    print(f"Watchtower Live Bridge running at {url}", flush=True)
    if "--no-browser" not in sys.argv:
        threading.Timer(0.8, lambda: webbrowser.open(url)).start()
    ReusableServer(("127.0.0.1", HTTP_PORT), Handler).serve_forever()
