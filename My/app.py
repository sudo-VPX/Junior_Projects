import base64
import ctypes
import json
import os
import re
import threading
import time
from datetime import datetime
from pathlib import Path

import serial
import serial.tools.list_ports
import webview


BASE_DIR = Path(__file__).resolve().parent
UI_PATH = BASE_DIR / "ui" / "index.html"
ICON_PATH = BASE_DIR / "assets" / "radar_icon.ico"
SKETCH_PATH = BASE_DIR / "arduino" / "Radar_ESP8266" / "Radar_ESP8266.ino"
SNAPSHOT_DIR = BASE_DIR / "snapshots"

READING_RE = re.compile(r"^\s*(-?\d+(?:\.\d+)?)\s*[,;:\s]\s*(-?\d+(?:\.\d+)?)\s*\.?\s*$")


class RadarAPI:
    def __init__(self):
        self._window = None
        self._serial: serial.Serial | None = None
        self._lock = threading.Lock()
        self._stop_event = threading.Event()
        self._reader_thread: threading.Thread | None = None

    def set_window(self, window):
        self._window = window

    def _emit_js(self, fn_name: str, *args):
        if not self._window:
            return
        serialized = ", ".join(json.dumps(a) for a in args)
        try:
            self._window.evaluate_js(f"window.{fn_name} && window.{fn_name}({serialized});")
        except Exception:
            pass

    def list_ports(self):
        ports = []
        for p in serial.tools.list_ports.comports():
            desc = p.description or "Serial Device"
            label = f"{p.device} — {desc}"
            lower = f"{desc} {p.manufacturer or ''}".lower()
            is_arduino = any(k in lower for k in ("arduino", "esp8266", "nodemcu", "ch340", "cp210", "ftdi", "usb serial", "uno"))
            ports.append({
                "device": p.device,
                "description": desc,
                "label": label,
                "is_arduino": is_arduino,
            })
        return ports

    def connect(self, port: str, baud: int = 9600):
        self.disconnect()
        try:
            ser = serial.Serial(port=port, baudrate=int(baud), timeout=0.1)
            # MCU resets briefly when DTR opens serial; flush bootloader banner
            time.sleep(0.35)
            ser.reset_input_buffer()
        except Exception as exc:
            return {"ok": False, "error": str(exc)}

        with self._lock:
            self._serial = ser
            self._stop_event.clear()
            self._reader_thread = threading.Thread(target=self._read_loop, daemon=True)
            self._reader_thread.start()

        self._emit_js("onSerialStatus", True, f"Connected to {port} @ {baud} baud")
        return {"ok": True}

    def disconnect(self):
        self._stop_event.set()
        with self._lock:
            ser = self._serial
            self._serial = None
        if ser is not None:
            try:
                ser.close()
            except Exception:
                pass
        self._emit_js("onSerialStatus", False, "Disconnected")
        return {"ok": True}

    def send_command(self, cmd: str):
        with self._lock:
            ser = self._serial
        if ser is None or not ser.is_open:
            return {"ok": False, "error": "Not connected"}
        try:
            payload = (cmd.strip() + "\n").encode("utf-8")
            ser.write(payload)
            return {"ok": True}
        except Exception as exc:
            return {"ok": False, "error": str(exc)}

    def save_snapshot(self, data_url: str):
        try:
            SNAPSHOT_DIR.mkdir(parents=True, exist_ok=True)
            _, b64 = data_url.split(",", 1)
            raw = base64.b64decode(b64)
            filename = f"radar-{datetime.now().strftime('%Y%m%d-%H%M%S')}.png"
            out_path = SNAPSHOT_DIR / filename
            out_path.write_bytes(raw)
            return {"ok": True, "filename": filename, "path": str(out_path)}
        except Exception as exc:
            return {"ok": False, "error": str(exc)}

    def open_sketch(self):
        try:
            if SKETCH_PATH.exists():
                os.startfile(str(SKETCH_PATH))
                return {"ok": True}
            return {"ok": False, "error": "Sketch file not found"}
        except Exception as exc:
            return {"ok": False, "error": str(exc)}

    def open_folder(self):
        try:
            os.startfile(str(BASE_DIR))
            return {"ok": True}
        except Exception as exc:
            return {"ok": False, "error": str(exc)}

    def _parse_and_emit(self, packet: str):
        m = READING_RE.match(packet)
        if not m:
            return
        angle = float(m.group(1))
        distance = float(m.group(2))
        if 0.0 <= angle <= 180.0:
            self._emit_js("onSerialReading", angle, distance)

    def _read_loop(self):
        buf = ""
        while not self._stop_event.is_set():
            with self._lock:
                ser = self._serial
            if ser is None or not ser.is_open:
                break

            try:
                waiting = ser.in_waiting
                chunk = ser.read(waiting if waiting > 0 else 1)
            except Exception:
                self._emit_js("onSerialStatus", False, "Serial connection lost")
                break

            if not chunk:
                continue

            buf += chunk.decode("utf-8", errors="ignore")

            if "\n" in buf or "\r" in buf:
                lines = re.split(r"\r?\n|\r", buf)
                buf = lines.pop()
                for line in lines:
                    if line.strip():
                        self._parse_and_emit(line)
            elif len(buf) > 48 and "." in buf:
                # Fallback for classic Processing sketches ending packets with '.' without '\n'
                parts = buf.split(".")
                buf = parts.pop()
                for part in parts:
                    if part.strip():
                        self._parse_and_emit(part)

        with self._lock:
            if self._serial is not None:
                try:
                    self._serial.close()
                except Exception:
                    pass
                self._serial = None


def main():
    if os.name == "nt":
        try:
            ctypes.windll.shell32.SetCurrentProcessExplicitAppUserModelID("FerroFy.RadarGUI.1")
        except Exception:
            pass

    api = RadarAPI()
    window = webview.create_window(
        title="Radar GUI",
        url=UI_PATH.as_uri(),
        js_api=api,
        width=1240,
        height=780,
        min_size=(940, 620),
        background_color="#050a08",
    )
    api.set_window(window)

    def on_closed():
        api.disconnect()

    window.events.closed += on_closed

    icon_arg = str(ICON_PATH) if ICON_PATH.exists() else None
    webview.start(icon=icon_arg, debug=False)


if __name__ == "__main__":
    main()
