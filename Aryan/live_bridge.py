import http.server
import json
import os
import sys
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
import webbrowser
import serial
import serial.tools.list_ports

PREFERRED_PORT = "COM8"
BAUD = 115200
HTTP_PORT = 8080
BASE_DIR = os.path.dirname(os.path.abspath(__file__))

THINGSPEAK_CHANNEL_ID = "3606277"
THINGSPEAK_WRITE_KEY = "HO9RBFCX6JPB678S"
THINGSPEAK_READ_KEY = "G4WDSAW2A7GS14WK"
THINGSPEAK_UPDATE_URL = "https://api.thingspeak.com/update"
THINGSPEAK_FEED_URL = f"https://api.thingspeak.com/channels/{THINGSPEAK_CHANNEL_ID}/feeds.json"
THINGSPEAK_CHANNEL_URL = f"https://thingspeak.mathworks.com/channels/{THINGSPEAK_CHANNEL_ID}/private_show"
THINGSPEAK_MIN_INTERVAL = 15.2
THINGSPEAK_AUTO_INTERVAL = 16.0

MODE_CODES = {
    "DISARMED": 0,
    "ARMED": 1,
    "WARNING": 2,
    "INTRUSION": 3,
    "FIRE": 4,
}

lock = threading.Lock()
cloud_lock = threading.Lock()
ser = None
active_port = None
last_ok_time = 0.0
latest_data = None

cloud_state = {
    "enabled": True,
    "source": "pc_bridge",
    "channel_id": THINGSPEAK_CHANNEL_ID,
    "channel_url": THINGSPEAK_CHANNEL_URL,
    "interval_sec": int(THINGSPEAK_AUTO_INTERVAL),
    "uploading": False,
    "last_upload_at": "",
    "last_upload_epoch": 0.0,
    "last_entry_id": None,
    "upload_count": 0,
    "last_error": "",
    "status_text": "Waiting for ESP8266 USB data...",
    "esp_sta": False,
}
last_uploaded_mode = None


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
    global latest_json, latest_data, last_ok_time
    ser.write(b"\nJSON\n")
    ser.flush()
    deadline = time.time() + 0.5
    while time.time() < deadline:
        line = ser.readline().decode("utf-8", "replace").strip()
        if line.startswith("{") and line.endswith("}"):
            data = json.loads(line)
            data["usb_ok"] = True
            data["port"] = active_port
            with cloud_lock:
                latest_data = dict(data)
            latest_json = json.dumps(data)
            last_ok_time = time.time()
            return True
    return False


def cloud_snapshot():
    with cloud_lock:
        snap = dict(cloud_state)
        last_ep = snap.get("last_upload_epoch", 0.0)
        if last_ep > 0 and snap["enabled"] and not snap["esp_sta"]:
            rem = max(0, int(round(THINGSPEAK_AUTO_INTERVAL - (time.time() - last_ep))))
            snap["next_upload_in"] = rem
        else:
            snap["next_upload_in"] = 0
        return snap


def build_status_json():
    try:
        data = json.loads(latest_json)
    except Exception:
        data = json.loads(disconnected_payload())
    data["cloud"] = cloud_snapshot()
    return json.dumps(data)


def build_thingspeak_params(data):
    dist = data.get("dist", -1.0)
    gas = int(data.get("gas", 0))
    dht_ok = bool(data.get("dht", False))
    temp = data.get("temp", 0.0)
    hum = data.get("hum", 0.0)
    mode = str(data.get("mode", "DISARMED"))
    mode_code = MODE_CODES.get(mode, 0)
    event = str(data.get("event", "Ready"))

    params = {
        "api_key": THINGSPEAK_WRITE_KEY,
        "field1": str(gas),
        "field2": f"{float(dist):.1f}" if float(dist) >= 0 else "-1",
        "field5": str(mode_code),
    }
    if dht_ok:
        params["field3"] = f"{float(temp):.1f}"
        params["field4"] = f"{float(hum):.1f}"

    d_str = f"{float(dist):.1f}cm" if float(dist) >= 0 else "--"
    t_str = f"{float(temp):.1f}C/{float(hum):.0f}%" if dht_ok else "--"
    params["status"] = f"{mode} | D={d_str} | Gas={gas} | {t_str} | {event}"[:250]
    return params


def upload_to_thingspeak(force=False):
    global last_uploaded_mode
    with cloud_lock:
        if latest_data is None or not latest_data.get("usb_ok"):
            cloud_state["status_text"] = "Waiting for ESP8266 USB data..."
            return False, None, "ESP8266 not connected over USB"
        if cloud_state["uploading"]:
            return False, None, "Upload already in progress"
        now = time.time()
        elapsed = now - cloud_state["last_upload_epoch"]
        if cloud_state["last_upload_epoch"] > 0 and elapsed < THINGSPEAK_MIN_INTERVAL:
            wait_s = max(1, int(round(THINGSPEAK_MIN_INTERVAL - elapsed)))
            msg = f"ThingSpeak 15s rate limit: wait {wait_s}s"
            if force:
                return False, None, msg
            return False, None, ""
        snapshot = dict(latest_data)
        cloud_state["uploading"] = True
        cloud_state["status_text"] = "Uploading to ThingSpeak..."

    entry_id = None
    err_msg = ""
    ok = False
    try:
        params = build_thingspeak_params(snapshot)
        body = urllib.parse.urlencode(params).encode("utf-8")
        req = urllib.request.Request(
            THINGSPEAK_UPDATE_URL,
            data=body,
            headers={"Content-Type": "application/x-www-form-urlencoded"},
            method="POST",
        )
        with urllib.request.urlopen(req, timeout=8) as resp:
            raw = resp.read().decode("utf-8", "replace").strip()
        if raw.isdigit() and int(raw) > 0:
            entry_id = int(raw)
            ok = True
        else:
            err_msg = f"Rejected by ThingSpeak (response={raw})"
    except urllib.error.HTTPError as e:
        err_msg = f"HTTP {e.code}: {e.reason}"
    except Exception as e:
        err_msg = str(e)

    now = time.time()
    with cloud_lock:
        cloud_state["uploading"] = False
        if ok:
            cloud_state["last_upload_epoch"] = now
            cloud_state["last_upload_at"] = time.strftime("%H:%M:%S")
            cloud_state["last_entry_id"] = entry_id
            cloud_state["upload_count"] += 1
            cloud_state["last_error"] = ""
            cloud_state["status_text"] = f"Uploaded entry #{entry_id}"
            last_uploaded_mode = snapshot.get("mode")
            print(
                f"[CLOUD] Uploaded entry #{entry_id} | {snapshot.get('mode')} "
                f"| D={snapshot.get('dist')} | Gas={snapshot.get('gas')}",
                flush=True,
            )
        else:
            cloud_state["last_error"] = err_msg
            cloud_state["status_text"] = f"Upload failed: {err_msg}"
            print(f"[CLOUD] {err_msg}", flush=True)

    if ok:
        return True, entry_id, f"Uploaded entry #{entry_id}"
    return False, None, err_msg


def fetch_cloud_history(results=8):
    qs = urllib.parse.urlencode({"api_key": THINGSPEAK_READ_KEY, "results": str(results)})
    url = f"{THINGSPEAK_FEED_URL}?{qs}"
    req = urllib.request.Request(url, method="GET")
    with urllib.request.urlopen(req, timeout=8) as resp:
        return json.loads(resp.read().decode("utf-8", "replace"))


def cloud_loop():
    while True:
        try:
            should_upload = False
            with cloud_lock:
                snap = latest_data
                enabled = cloud_state["enabled"]
                esp_sta = bool(snap and snap.get("wifi_sta"))
                cloud_state["esp_sta"] = esp_sta

                if snap is None or not snap.get("usb_ok"):
                    if enabled:
                        cloud_state["status_text"] = "Waiting for ESP8266 USB data..."
                elif esp_sta:
                    cloud_state["status_text"] = "ESP8266 uploading directly via Wi-Fi"
                elif not enabled:
                    cloud_state["status_text"] = "Auto-upload paused"
                else:
                    now = time.time()
                    elapsed = now - cloud_state["last_upload_epoch"]
                    mode_changed = (
                        last_uploaded_mode is not None
                        and snap.get("mode") != last_uploaded_mode
                    )
                    if cloud_state["last_upload_epoch"] == 0.0:
                        should_upload = True
                    elif mode_changed and elapsed >= THINGSPEAK_MIN_INTERVAL:
                        should_upload = True
                    elif elapsed >= THINGSPEAK_AUTO_INTERVAL:
                        should_upload = True

            if should_upload:
                upload_to_thingspeak(force=False)
        except Exception as e:
            print(f"[CLOUD] Loop error: {e}", flush=True)
        time.sleep(0.5)


def poll_loop():
    global latest_json, latest_data
    while True:
        try:
            with lock:
                if ser is None or not ser.is_open:
                    open_serial_locked()
                ok = fetch_json_locked()
                if not ok and (time.time() - last_ok_time > 2.5):
                    with cloud_lock:
                        latest_data = None
                    latest_json = disconnected_payload("ESP8266 not responding on " + str(active_port))
        except Exception as e:
            with lock:
                close_serial_locked()
                with cloud_lock:
                    latest_data = None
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
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body if isinstance(body, bytes) else body.encode("utf-8"))

    def do_OPTIONS(self):
        self._send(204, "text/plain", b"")

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path in ("/", "/index.html"):
            with open(os.path.join(BASE_DIR, "index.html"), "rb") as f:
                self._send(200, "text/html; charset=utf-8", f.read())
        elif parsed.path == "/api/status":
            self._send(200, "application/json", build_status_json())
        elif parsed.path == "/api/cloud/history":
            try:
                data = fetch_cloud_history(8)
                self._send(200, "application/json", json.dumps(data))
            except Exception as e:
                self._send(502, "application/json", json.dumps({"error": str(e)}))
        else:
            self._send(404, "text/plain", "Not found")

    def _send_serial_cmd(self, cmd_line):
        msg = "ESP8266 disconnected"
        try:
            with lock:
                if ser is None or not ser.is_open:
                    open_serial_locked()
                ser.reset_input_buffer()
                ser.write(("\n" + cmd_line + "\n").encode("utf-8"))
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
        return msg

    def do_POST(self):
        parsed = urllib.parse.urlparse(self.path)
        qs = urllib.parse.parse_qs(parsed.query)
        if parsed.path == "/api/pin":
            code = (qs.get("code") or [""])[0].strip()
            msg = self._send_serial_cmd("PIN:" + code)
            print(f"[POST /api/pin] code={code} -> {msg}", flush=True)
            self._send(200, "application/json", json.dumps({"message": msg}))
        elif parsed.path == "/api/wifi":
            ssid = (qs.get("ssid") or [""])[0].strip()
            pwd = (qs.get("pass") or [""])[0]
            msg = self._send_serial_cmd(f"WIFI:{ssid},{pwd}")
            print(f"[POST /api/wifi] ssid={ssid} -> {msg}", flush=True)
            self._send(200, "application/json", json.dumps({"message": msg}))
        elif parsed.path == "/api/cloud/upload":
            ok, entry_id, msg = upload_to_thingspeak(force=True)
            self._send(
                200,
                "application/json",
                json.dumps({
                    "ok": ok,
                    "entry_id": entry_id,
                    "message": msg,
                    "cloud": cloud_snapshot(),
                }),
            )
        elif parsed.path == "/api/cloud/toggle":
            val = (qs.get("enabled") or [""])[0].strip().lower()
            with cloud_lock:
                if val in ("1", "true", "on"):
                    cloud_state["enabled"] = True
                elif val in ("0", "false", "off"):
                    cloud_state["enabled"] = False
                else:
                    cloud_state["enabled"] = not cloud_state["enabled"]
                enabled = cloud_state["enabled"]
                cloud_state["status_text"] = (
                    "Auto-upload enabled" if enabled else "Auto-upload paused"
                )
            self._send(
                200,
                "application/json",
                json.dumps({
                    "ok": True,
                    "enabled": enabled,
                    "message": "Cloud auto-upload " + ("enabled" if enabled else "paused"),
                    "cloud": cloud_snapshot(),
                }),
            )
        else:
            self._send(404, "text/plain", "Not found")


if __name__ == "__main__":
    t_poll = threading.Thread(target=poll_loop, daemon=True)
    t_poll.start()
    t_cloud = threading.Thread(target=cloud_loop, daemon=True)
    t_cloud.start()
    url = f"http://localhost:{HTTP_PORT}"
    print(f"Watchtower Live Bridge running at {url}", flush=True)
    print(f"ThingSpeak Cloud Sync -> {THINGSPEAK_CHANNEL_URL}", flush=True)
    if "--no-browser" not in sys.argv:
        threading.Timer(0.8, lambda: webbrowser.open(url)).start()
    ReusableServer(("127.0.0.1", HTTP_PORT), Handler).serve_forever()
