#pragma once
#include <pgmspace.h>

const char INDEX_HTML[] PROGMEM = R"WEB_ASSET(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>ESP Smart Home</title>
  <link rel="stylesheet" href="/Style.css" />
</head>
<body>
  <div class="app">
    <header class="topbar">
      <div class="brand">
        <div class="logo">🏠</div>
        <div>
          <h1>ESP Smart Home</h1>
          <p class="subtitle">Hotspot: <strong>ESP</strong> &bull; 192.168.4.1</p>
        </div>
      </div>
      <span class="pill online" id="connPill"><span class="dot"></span> Live</span>
    </header>

    <nav class="tabs">
      <button class="tab active" data-tab="dashboard">Dashboard</button>
      <button class="tab" data-tab="automation">Automation</button>
      <button class="tab" data-tab="wiring">Pinout</button>
    </nav>

    <!-- DASHBOARD -->
    <section class="tab-panel active" id="tab-dashboard">
      <div class="sensor-grid">
        <div class="card sensor">
          <div class="label">Temperature</div>
          <div class="metric" id="tempVal">-- &deg;C</div>
          <div class="submetric" id="tempHint">DHT11</div>
        </div>

        <div class="card sensor">
          <div class="label">Humidity</div>
          <div class="metric" id="humVal">-- %</div>
          <div class="progress-wrap"><div class="progress-bar" id="humBar"></div></div>
        </div>

        <div class="card sensor">
          <div class="label">Light Level</div>
          <div class="metric" id="lightVal">-- %</div>
          <div class="submetric" id="lightDesc">--</div>
        </div>

        <div class="card sensor">
          <div class="label">Motion (PIR)</div>
          <div class="metric motion-text" id="motionVal">Clear</div>
          <div class="submetric" id="motionHint">BS312 Sensor</div>
        </div>
      </div>

      <div class="control-grid">
        <div class="card control">
          <div class="ctrl-header">
            <div>
              <h3>12V Fan</h3>
              <span class="pin-tag">Relay &bull; D1</span>
            </div>
            <span class="status-badge" id="fanBadge">OFF</span>
          </div>
          <button class="btn" id="fanBtn" onclick="sendAction('fan')">Turn ON</button>
          <div class="ctrl-footer">
            <span>Auto &ge; <span id="fanThreshLbl">28</span>&deg;C</span>
            <button class="chip" id="autoTempChip" onclick="sendAction('autotemp')">AUTO: ON</button>
          </div>
        </div>

        <div class="card control">
          <div class="ctrl-header">
            <div>
              <h3>Blue LED</h3>
              <span class="pin-tag">Pin D6</span>
            </div>
            <span class="status-badge" id="blueBadge">OFF</span>
          </div>
          <button class="btn" id="blueBtn" onclick="sendAction('blue')">Turn ON</button>
          <div class="ctrl-footer">
            <span>Light Off &rarr; ON</span>
            <button class="chip" id="autoLightChip1" onclick="sendAction('autolight')">AUTO: ON</button>
          </div>
        </div>

        <div class="card control">
          <div class="ctrl-header">
            <div>
              <h3>Yellow LED</h3>
              <span class="pin-tag">Pin D7</span>
            </div>
            <span class="status-badge" id="yellowBadge">OFF</span>
          </div>
          <button class="btn" id="yellowBtn" onclick="sendAction('yellow')">Turn ON</button>
          <div class="ctrl-footer">
            <span>Temp &lt; <span id="yellowThreshLbl">28</span>&deg;C / Dark</span>
            <button class="chip" id="autoLightChip2" onclick="sendAction('autolight')">AUTO: ON</button>
          </div>
        </div>

        <div class="card control">
          <div class="ctrl-header">
            <div>
              <h3>Buzzer</h3>
              <span class="pin-tag">Pin D8</span>
            </div>
            <span class="status-badge" id="buzzBadge">OFF</span>
          </div>
          <div class="btn-row">
            <button class="btn" id="buzzBtn" onclick="sendAction('buzzer')">Sound</button>
            <button class="btn secondary" onclick="sendAction('beep')">Beep</button>
          </div>
          <div class="ctrl-footer">
            <span>Motion &rarr; Beeps</span>
            <button class="chip" id="autoMotionChip" onclick="sendAction('automotion')">AUTO: ON</button>
          </div>
        </div>
      </div>

      <div class="quick-bar">
        <button class="btn secondary" onclick="sendAction('all_off')">All OFF (Manual)</button>
        <button class="btn secondary" onclick="sendAction('auto_all')">Enable All Auto</button>
      </div>
    </section>

    <!-- AUTOMATION -->
    <section class="tab-panel" id="tab-automation">
      <div class="auto-stack">
        <div class="card setting-card">
          <div class="ctrl-header">
            <div>
              <h3>Temperature Rule</h3>
              <p class="submetric">Temp &ge; threshold &rarr; <strong>Fan ON</strong> &bull; Temp &lt; threshold &rarr; <strong>Yellow LED ON</strong></p>
            </div>
            <button class="chip" id="autoTempBtn2" onclick="sendAction('autotemp')">ON</button>
          </div>
          <div class="setting-row">
            <label for="tempThreshInput">Selected Temp: <strong id="tempThreshVal">28</strong> &deg;C</label>
            <input type="range" id="tempThreshInput" min="15" max="42" value="28"
              oninput="document.getElementById('tempThreshVal').innerText=this.value"
              onchange="saveConfig('temp', this.value)" />
          </div>
        </div>

        <div class="card setting-card">
          <div class="ctrl-header">
            <div>
              <h3>Light Rule (LDR)</h3>
              <p class="submetric">When light is off / dark (&lt; threshold) &rarr; <strong>Both LEDs ON</strong></p>
            </div>
            <button class="chip" id="autoLightBtn2" onclick="sendAction('autolight')">ON</button>
          </div>
          <div class="setting-row">
            <label for="lightThreshInput">Dark Threshold: <strong id="lightThreshVal">35</strong> %</label>
            <input type="range" id="lightThreshInput" min="5" max="90" value="35"
              oninput="document.getElementById('lightThreshVal').innerText=this.value"
              onchange="saveConfig('light', this.value)" />
          </div>
          <div class="ctrl-footer">
            <span>If Bright/Dark looks reversed on your LDR module</span>
            <button class="chip" id="invertLdrBtn" onclick="sendAction('invertldr')">Invert LDR: OFF</button>
          </div>
        </div>

        <div class="card setting-card">
          <div class="ctrl-header">
            <div>
              <h3>Motion Rule (PIR)</h3>
              <p class="submetric">When BS312 detects motion &rarr; <strong>Buzzer Beeps</strong></p>
            </div>
            <button class="chip" id="autoMotionBtn2" onclick="sendAction('automotion')">ON</button>
          </div>
        </div>
      </div>
    </section>

    <!-- PINOUT -->
    <section class="tab-panel" id="tab-wiring">
      <div class="card">
        <h3>Hardware Pinout</h3>
        <table class="pin-table">
          <thead>
            <tr><th>Component</th><th>ESP Pin</th><th>Wiring</th></tr>
          </thead>
          <tbody>
            <tr><td>DHT11 Module</td><td>D2 (GPIO4)</td><td>VCC &rarr; 3.3V, GND &rarr; GND</td></tr>
            <tr><td>LDR Module (AO)</td><td>A0</td><td>VCC &rarr; 3.3V, GND &rarr; GND</td></tr>
            <tr><td>BS312 PIR</td><td>D5 (GPIO14)</td><td>+ &rarr; 3.3V, - &rarr; GND</td></tr>
            <tr><td>5V Relay &rarr; 12V Fan</td><td>D1 (GPIO5)</td><td>DC+ &rarr; VIN, DC- &rarr; GND; 9V+ &rarr; COM, NO &rarr; Fan+</td></tr>
            <tr><td>Blue LED (+1K)</td><td>D6 (GPIO12)</td><td>Short leg &rarr; GND</td></tr>
            <tr><td>Yellow LED (+1K)</td><td>D7 (GPIO13)</td><td>Short leg &rarr; GND</td></tr>
            <tr><td>Buzzer</td><td>D8 (GPIO15)</td><td>+ &rarr; D8, - &rarr; GND</td></tr>
          </tbody>
        </table>
      </div>
    </section>
  </div>

  <script src="/JS.js"></script>
</body>
</html>

)WEB_ASSET";

const char STYLE_CSS[] PROGMEM = R"WEB_ASSET(
:root {
  --bg: #0b1120;
  --surface: #131c31;
  --surface-2: #1c2845;
  --border: #253452;
  --text: #f1f5f9;
  --muted: #94a3b8;
  --accent: #38bdf8;
  --green: #22c55e;
  --blue: #3b82f6;
  --yellow: #eab308;
  --red: #ef4444;
}

* {
  box-sizing: border-box;
  margin: 0;
  padding: 0;
  font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
}

body {
  background: var(--bg);
  color: var(--text);
  min-height: 100vh;
  padding: 20px;
}

.app {
  max-width: 920px;
  margin: 0 auto;
}

.topbar {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 12px;
  padding-bottom: 16px;
  border-bottom: 1px solid var(--border);
  margin-bottom: 18px;
}

.brand {
  display: flex;
  align-items: center;
  gap: 12px;
}

.logo {
  width: 42px;
  height: 42px;
  border-radius: 12px;
  background: var(--surface);
  border: 1px solid var(--border);
  display: grid;
  place-items: center;
  font-size: 1.3rem;
}

h1 {
  font-size: 1.25rem;
  font-weight: 700;
}

.subtitle {
  font-size: 0.82rem;
  color: var(--muted);
}

.pill {
  background: var(--surface);
  border: 1px solid var(--border);
  padding: 6px 12px;
  border-radius: 999px;
  font-size: 0.8rem;
  display: inline-flex;
  align-items: center;
  gap: 6px;
  color: #bbf7d0;
}

.dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: var(--green);
}

.pill.offline {
  color: #fecaca;
}

.pill.offline .dot {
  background: var(--red);
}

.tabs {
  display: flex;
  gap: 8px;
  margin-bottom: 20px;
}

.tab {
  background: var(--surface);
  border: 1px solid var(--border);
  color: var(--muted);
  padding: 8px 18px;
  border-radius: 10px;
  cursor: pointer;
  font-weight: 600;
  font-size: 0.9rem;
}

.tab.active {
  background: var(--accent);
  color: #082f49;
  border-color: var(--accent);
}

.tab-panel {
  display: none;
}

.tab-panel.active {
  display: block;
}

.sensor-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(190px, 1fr));
  gap: 14px;
  margin-bottom: 18px;
}

.control-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(210px, 1fr));
  gap: 14px;
  margin-bottom: 16px;
}

.card {
  background: var(--surface);
  border: 1px solid var(--border);
  border-radius: 14px;
  padding: 16px;
}

.label {
  color: var(--muted);
  font-size: 0.82rem;
  margin-bottom: 6px;
}

.metric {
  font-size: 1.75rem;
  font-weight: 700;
  margin-bottom: 4px;
}

.submetric {
  font-size: 0.8rem;
  color: var(--muted);
}

.progress-wrap {
  width: 100%;
  height: 5px;
  background: var(--surface-2);
  border-radius: 999px;
  overflow: hidden;
  margin-top: 8px;
}

.progress-bar {
  height: 100%;
  width: 0%;
  background: var(--accent);
  transition: width 0.3s ease;
}

.motion-text.alert {
  color: var(--red);
}

.control {
  display: flex;
  flex-direction: column;
  gap: 12px;
}

.ctrl-header {
  display: flex;
  justify-content: space-between;
  align-items: flex-start;
  gap: 8px;
}

.ctrl-header h3 {
  font-size: 0.98rem;
  margin-bottom: 2px;
}

.pin-tag {
  font-size: 0.74rem;
  color: var(--muted);
}

.status-badge {
  font-size: 0.72rem;
  font-weight: 700;
  padding: 3px 9px;
  border-radius: 999px;
  background: var(--surface-2);
  color: var(--muted);
}

.status-badge.on { background: rgba(34, 197, 94, 0.2); color: #4ade80; }
.status-badge.blue { background: rgba(59, 130, 246, 0.25); color: #60a5fa; }
.status-badge.yellow { background: rgba(234, 179, 8, 0.25); color: #facc15; }
.status-badge.red { background: rgba(239, 68, 68, 0.25); color: #f87171; }

.btn-row {
  display: flex;
  gap: 8px;
}

.btn {
  flex: 1;
  border: none;
  border-radius: 10px;
  padding: 10px 14px;
  background: var(--surface-2);
  color: var(--text);
  font-weight: 600;
  cursor: pointer;
}

.btn:hover {
  filter: brightness(1.1);
}

.btn.secondary {
  flex: 0 0 auto;
  background: #23304d;
}

.btn.active-green { background: var(--green); color: #052e16; }
.btn.active-blue { background: var(--blue); color: #fff; }
.btn.active-yellow { background: var(--yellow); color: #422006; }
.btn.active-red { background: var(--red); color: #fff; }

.ctrl-footer {
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-size: 0.78rem;
  color: var(--muted);
  border-top: 1px solid var(--border);
  padding-top: 10px;
  gap: 8px;
}

.chip {
  background: var(--surface-2);
  border: 1px solid var(--border);
  color: var(--muted);
  border-radius: 8px;
  padding: 4px 10px;
  font-size: 0.74rem;
  font-weight: 600;
  cursor: pointer;
  white-space: nowrap;
}

.chip.on {
  background: rgba(56, 189, 248, 0.18);
  border-color: var(--accent);
  color: var(--accent);
}

.quick-bar {
  display: flex;
  gap: 10px;
  flex-wrap: wrap;
}

.auto-stack {
  display: flex;
  flex-direction: column;
  gap: 14px;
}

.setting-card {
  display: flex;
  flex-direction: column;
  gap: 12px;
}

.setting-row {
  display: flex;
  flex-direction: column;
  gap: 8px;
  font-size: 0.9rem;
}

input[type="range"] {
  width: 100%;
  accent-color: var(--accent);
}

.pin-table {
  width: 100%;
  border-collapse: collapse;
  margin-top: 10px;
  font-size: 0.86rem;
}

.pin-table th, .pin-table td {
  text-align: left;
  padding: 10px 8px;
  border-bottom: 1px solid var(--border);
}

.pin-table th {
  color: var(--accent);
}

)WEB_ASSET";

const char APP_JS[] PROGMEM = R"WEB_ASSET(
document.querySelectorAll(".tab").forEach((btn) => {
  btn.addEventListener("click", () => {
    document.querySelectorAll(".tab").forEach((t) => t.classList.remove("active"));
    document.querySelectorAll(".tab-panel").forEach((p) => p.classList.remove("active"));
    btn.classList.add("active");
    document.getElementById("tab-" + btn.dataset.tab).classList.add("active");
  });
});

function setDeviceUI(btnId, badgeId, isOn, btnClass, badgeClass, onLabel, offLabel) {
  const btn = document.getElementById(btnId);
  const badge = document.getElementById(badgeId);
  btn.innerText = isOn ? onLabel : offLabel;
  btn.className = "btn" + (isOn ? " " + btnClass : "");
  badge.innerText = isOn ? "ON" : "OFF";
  badge.className = "status-badge" + (isOn ? " " + badgeClass : "");
}

function setChip(id, isOn, text) {
  const el = document.getElementById(id);
  el.innerText = text;
  el.className = "chip" + (isOn ? " on" : "");
}

async function fetchStatus() {
  try {
    const res = await fetch("/api/status");
    const d = await res.json();

    const pill = document.getElementById("connPill");
    pill.className = "pill online";
    pill.innerHTML = '<span class="dot"></span> Live';

    // DHT11
    if (d.hasDht) {
      document.getElementById("tempVal").innerHTML = d.temp.toFixed(1) + " &deg;C";
      document.getElementById("tempHint").innerText =
        d.temp >= d.tempThresh ? "Above threshold (Fan Zone)" : "Below threshold (Yellow LED Zone)";
      document.getElementById("humVal").innerText = d.hum.toFixed(0) + " %";
      document.getElementById("humBar").style.width = Math.min(100, Math.max(0, d.hum)) + "%";
    } else {
      document.getElementById("tempVal").innerHTML = "-- &deg;C";
      document.getElementById("tempHint").innerText = "Waiting for DHT11...";
      document.getElementById("humVal").innerText = "-- %";
    }

    // LDR
    document.getElementById("lightVal").innerText = d.light + " %";
    document.getElementById("lightDesc").innerText =
      d.light < d.lightThresh ? "Dark (Light Off)" : "Bright";

    // PIR
    const motionEl = document.getElementById("motionVal");
    if (d.motion) {
      motionEl.innerText = "Detected!";
      motionEl.className = "metric motion-text alert";
    } else {
      motionEl.innerText = "Clear";
      motionEl.className = "metric motion-text";
    }

    // Outputs
    setDeviceUI("fanBtn", "fanBadge", d.fan, "active-green", "on", "Turn OFF", "Turn ON");
    setDeviceUI("blueBtn", "blueBadge", d.blue, "active-blue", "blue", "Turn OFF", "Turn ON");
    setDeviceUI("yellowBtn", "yellowBadge", d.yellow, "active-yellow", "yellow", "Turn OFF", "Turn ON");
    setDeviceUI("buzzBtn", "buzzBadge", d.buzzer, "active-red", "red", "Stop", "Sound");

    // Automation Chips
    setChip("autoTempChip", d.autotemp, "AUTO: " + (d.autotemp ? "ON" : "OFF"));
    setChip("autoLightChip1", d.autolight, "AUTO: " + (d.autolight ? "ON" : "OFF"));
    setChip("autoLightChip2", d.autolight, "AUTO: " + (d.autolight ? "ON" : "OFF"));
    setChip("autoMotionChip", d.automotion, "AUTO: " + (d.automotion ? "ON" : "OFF"));

    setChip("autoTempBtn2", d.autotemp, d.autotemp ? "ON" : "OFF");
    setChip("autoLightBtn2", d.autolight, d.autolight ? "ON" : "OFF");
    setChip("autoMotionBtn2", d.automotion, d.automotion ? "ON" : "OFF");
    setChip("invertLdrBtn", d.invertLdr, "Invert LDR: " + (d.invertLdr ? "ON" : "OFF"));

    // Threshold sync
    document.getElementById("fanThreshLbl").innerText = d.tempThresh;
    document.getElementById("yellowThreshLbl").innerText = d.tempThresh;

    const tInput = document.getElementById("tempThreshInput");
    if (document.activeElement !== tInput) {
      tInput.value = d.tempThresh;
      document.getElementById("tempThreshVal").innerText = d.tempThresh;
    }

    const lInput = document.getElementById("lightThreshInput");
    if (document.activeElement !== lInput) {
      lInput.value = d.lightThresh;
      document.getElementById("lightThreshVal").innerText = d.lightThresh;
    }
  } catch (err) {
    const pill = document.getElementById("connPill");
    pill.className = "pill offline";
    pill.innerHTML = '<span class="dot"></span> Offline';
  }
}

async function sendAction(target) {
  await fetch("/api/toggle?target=" + encodeURIComponent(target));
  fetchStatus();
}

async function saveConfig(type, val) {
  await fetch(`/api/config?type=${encodeURIComponent(type)}&val=${encodeURIComponent(val)}`);
  fetchStatus();
}

fetchStatus();
setInterval(fetchStatus, 1000);

)WEB_ASSET";
