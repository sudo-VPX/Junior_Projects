#ifndef WEB_UI_H
#define WEB_UI_H

#include <pgmspace.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no" />
  <title>Smart Irrigation &middot; ESP Wi-Fi</title>
  <style>
    :root {
      --bg: #08100e;
      --bg-accent: #0e1d19;
      --card: rgba(17, 30, 26, 0.92);
      --card-2: #152621;
      --border: rgba(74, 128, 109, 0.24);
      --text: #eef6f2;
      --muted: #8ea79d;
      --emerald: #10b981;
      --emerald-bright: #34d399;
      --sky: #38bdf8;
      --amber: #f59e0b;
      --red: #f87171;
      --radius: 18px;
      --shadow: 0 12px 32px rgba(0, 0, 0, 0.35);
    }

    * { box-sizing: border-box; margin: 0; padding: 0; }

    body {
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Inter, sans-serif;
      background:
        radial-gradient(900px 460px at 12% -8%, rgba(16, 185, 129, 0.16), transparent 60%),
        radial-gradient(700px 420px at 92% 4%, rgba(56, 189, 248, 0.12), transparent 55%),
        var(--bg);
      color: var(--text);
      min-height: 100vh;
      line-height: 1.45;
      -webkit-font-smoothing: antialiased;
    }

    .shell {
      max-width: 1240px;
      margin: 0 auto;
      padding: 16px;
    }

    /* Header */
    .topbar {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      justify-content: space-between;
      gap: 14px;
      padding: 14px 18px;
      background: var(--card);
      border: 1px solid var(--border);
      border-radius: var(--radius);
      box-shadow: var(--shadow);
      margin-bottom: 16px;
    }

    .brand {
      display: flex;
      align-items: center;
      gap: 12px;
    }

    .brand-mark {
      width: 42px;
      height: 42px;
      border-radius: 13px;
      background: linear-gradient(135deg, rgba(16, 185, 129, 0.28), rgba(56, 189, 248, 0.2));
      border: 1px solid rgba(52, 211, 153, 0.35);
      display: grid;
      place-items: center;
      color: var(--emerald-bright);
      flex-shrink: 0;
    }

    .brand-mark svg { width: 22px; height: 22px; }

    .brand h1 {
      font-size: 1.12rem;
      font-weight: 700;
      letter-spacing: -0.01em;
    }

    .brand-sub {
      font-size: 0.78rem;
      color: var(--muted);
      display: flex;
      flex-wrap: wrap;
      gap: 8px;
      align-items: center;
    }

    .net-chips {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      gap: 8px;
    }

    .chip {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 6px 11px;
      border-radius: 999px;
      font-size: 0.76rem;
      font-weight: 600;
      background: var(--card-2);
      border: 1px solid var(--border);
      color: var(--muted);
    }

    .chip.live {
      background: rgba(16, 185, 129, 0.14);
      border-color: rgba(52, 211, 153, 0.35);
      color: var(--emerald-bright);
    }

    .chip.warn {
      background: rgba(245, 158, 11, 0.14);
      border-color: rgba(245, 158, 11, 0.35);
      color: #fcd34d;
    }

    .chip.err {
      background: rgba(248, 113, 113, 0.15);
      border-color: rgba(248, 113, 113, 0.35);
      color: var(--red);
    }

    .pulse-dot {
      width: 7px;
      height: 7px;
      border-radius: 50%;
      background: currentColor;
      box-shadow: 0 0 8px currentColor;
      animation: blink 2s infinite;
    }

    @keyframes blink {
      0%, 100% { opacity: 1; }
      50% { opacity: 0.35; }
    }

    .banner {
      display: none;
      margin-bottom: 14px;
      padding: 11px 15px;
      border-radius: 12px;
      font-size: 0.84rem;
      background: rgba(56, 189, 248, 0.12);
      border: 1px solid rgba(56, 189, 248, 0.32);
      color: #bae6fd;
    }

    .banner.show { display: flex; align-items: center; justify-content: space-between; gap: 10px; }

    /* Grid */
    .grid {
      display: grid;
      grid-template-columns: repeat(12, 1fr);
      gap: 16px;
    }

    .card {
      background: var(--card);
      border: 1px solid var(--border);
      border-radius: var(--radius);
      padding: 18px;
      box-shadow: var(--shadow);
      display: flex;
      flex-direction: column;
      gap: 14px;
    }

    .col-4 { grid-column: span 4; }
    .col-5 { grid-column: span 5; }
    .col-7 { grid-column: span 7; }
    .col-8 { grid-column: span 8; }
    .col-12 { grid-column: span 12; }

    @media (max-width: 1024px) {
      .col-4 { grid-column: span 6; }
      .col-5, .col-7, .col-8 { grid-column: span 12; }
    }

    @media (max-width: 680px) {
      .shell { padding: 12px; }
      .col-4, .col-5, .col-7, .col-8 { grid-column: span 12; }
    }

    .card-head {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 8px;
    }

    .card-title {
      font-size: 0.94rem;
      font-weight: 700;
      letter-spacing: 0.01em;
      color: var(--text);
    }

    .pill {
      padding: 4px 10px;
      border-radius: 999px;
      font-size: 0.72rem;
      font-weight: 700;
      text-transform: uppercase;
      letter-spacing: 0.04em;
      background: var(--card-2);
      color: var(--muted);
      border: 1px solid var(--border);
    }

    .pill.ok { background: rgba(16, 185, 129, 0.16); color: var(--emerald-bright); border-color: rgba(52, 211, 153, 0.35); }
    .pill.dry { background: rgba(248, 113, 113, 0.16); color: var(--red); border-color: rgba(248, 113, 113, 0.35); }
    .pill.wet { background: rgba(56, 189, 248, 0.16); color: var(--sky); border-color: rgba(56, 189, 248, 0.35); }
    .pill.warn { background: rgba(245, 158, 11, 0.16); color: #fcd34d; border-color: rgba(245, 158, 11, 0.35); }

    /* Moisture Gauge */
    .gauge-box {
      position: relative;
      width: 196px;
      height: 196px;
      margin: 2px auto;
      display: grid;
      place-items: center;
    }

    .gauge-svg {
      width: 196px;
      height: 196px;
      transform: rotate(-90deg);
    }

    .gauge-track {
      fill: none;
      stroke: rgba(255, 255, 255, 0.07);
      stroke-width: 14;
    }

    .gauge-arc {
      fill: none;
      stroke: var(--emerald-bright);
      stroke-width: 14;
      stroke-linecap: round;
      stroke-dasharray: 477.52;
      stroke-dashoffset: 477.52;
      transition: stroke-dashoffset 0.55s cubic-bezier(0.22, 1, 0.36, 1), stroke 0.35s ease;
    }

    .thresh-marker {
      fill: #ffffff;
      stroke: var(--bg);
      stroke-width: 2.5;
      transition: transform 0.3s ease;
    }

    .gauge-mid {
      position: absolute;
      text-align: center;
      display: flex;
      flex-direction: column;
      align-items: center;
    }

    .gauge-pct {
      font-size: 2.4rem;
      font-weight: 800;
      letter-spacing: -0.03em;
      font-variant-numeric: tabular-nums;
      line-height: 1.05;
    }

    .gauge-adc {
      font-size: 0.76rem;
      color: var(--muted);
      margin-top: 4px;
      font-family: ui-monospace, SFMono-Regular, Consolas, monospace;
    }

    .meta-row {
      display: flex;
      justify-content: space-between;
      align-items: center;
      padding-top: 10px;
      border-top: 1px solid var(--border);
      font-size: 0.8rem;
      color: var(--muted);
    }

    .meta-row strong { color: var(--text); font-weight: 600; }

    /* Motor Control Card */
    .motor-hero {
      display: flex;
      align-items: center;
      gap: 14px;
      padding: 14px;
      border-radius: 14px;
      background: var(--card-2);
      border: 1px solid var(--border);
      transition: border-color 0.25s ease, background 0.25s ease;
    }

    .motor-hero.on {
      background: rgba(16, 185, 129, 0.11);
      border-color: rgba(52, 211, 153, 0.42);
    }

    .motor-orb {
      width: 50px;
      height: 50px;
      border-radius: 14px;
      display: grid;
      place-items: center;
      background: rgba(255, 255, 255, 0.05);
      color: var(--muted);
      flex-shrink: 0;
    }

    .motor-hero.on .motor-orb {
      background: rgba(16, 185, 129, 0.22);
      color: var(--emerald-bright);
    }

    .motor-orb svg { width: 26px; height: 26px; }
    .motor-hero.on .motor-orb svg { animation: spin 1.3s linear infinite; }

    @keyframes spin { to { transform: rotate(360deg); } }

    .motor-title { font-size: 1.02rem; font-weight: 700; }
    .motor-desc { font-size: 0.79rem; color: var(--muted); margin-top: 2px; }

    .segmented {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 6px;
      padding: 4px;
      border-radius: 12px;
      background: var(--bg);
      border: 1px solid var(--border);
    }

    .seg-btn {
      border: none;
      border-radius: 9px;
      padding: 9px 10px;
      font-size: 0.84rem;
      font-weight: 600;
      color: var(--muted);
      background: transparent;
      cursor: pointer;
      transition: all 0.18s ease;
    }

    .seg-btn.active {
      background: var(--card-2);
      color: var(--text);
      box-shadow: 0 2px 8px rgba(0, 0, 0, 0.25);
    }

    .btn-row {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 10px;
    }

    .btn {
      border: none;
      border-radius: 11px;
      padding: 10px 14px;
      font-size: 0.85rem;
      font-weight: 700;
      cursor: pointer;
      transition: transform 0.1s ease, opacity 0.15s ease, background 0.15s ease;
      display: inline-flex;
      align-items: center;
      justify-content: center;
      gap: 6px;
    }

    .btn:active { transform: scale(0.98); }
    .btn:hover { opacity: 0.92; }

    .btn-on { background: var(--emerald); color: #042217; }
    .btn-off { background: rgba(248, 113, 113, 0.15); color: var(--red); border: 1px solid rgba(248, 113, 113, 0.38); }
    .btn-primary { background: linear-gradient(135deg, var(--emerald), var(--emerald-bright)); color: #042217; width: 100%; }
    .btn-subtle { background: var(--card-2); color: var(--text); border: 1px solid var(--border); font-weight: 600; font-size: 0.78rem; padding: 8px 10px; }

    .aux-row {
      display: flex;
      align-items: center;
      justify-content: space-between;
      padding: 10px 12px;
      border-radius: 12px;
      background: var(--bg);
      border: 1px solid var(--border);
      font-size: 0.8rem;
    }

    .switch {
      position: relative;
      width: 44px;
      height: 24px;
      display: inline-block;
    }
    .switch input { opacity: 0; width: 0; height: 0; }
    .slider-sw {
      position: absolute;
      inset: 0;
      border-radius: 999px;
      background: #22352f;
      cursor: pointer;
      transition: background 0.2s;
    }
    .slider-sw::before {
      content: "";
      position: absolute;
      width: 18px;
      height: 18px;
      left: 3px;
      top: 3px;
      border-radius: 50%;
      background: #fff;
      transition: transform 0.2s;
    }
    .switch input:checked + .slider-sw { background: var(--emerald); }
    .switch input:checked + .slider-sw::before { transform: translateX(20px); }

    /* Environment Card */
    .env-grid {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 12px;
      flex: 1;
    }

    .env-tile {
      background: var(--card-2);
      border: 1px solid var(--border);
      border-radius: 14px;
      padding: 14px;
      display: flex;
      flex-direction: column;
      justify-content: space-between;
      gap: 8px;
    }

    .env-lbl { font-size: 0.76rem; color: var(--muted); font-weight: 600; text-transform: uppercase; letter-spacing: 0.04em; }
    .env-val { font-size: 2rem; font-weight: 800; font-variant-numeric: tabular-nums; line-height: 1.1; }
    .env-unit { font-size: 0.95rem; font-weight: 600; color: var(--muted); margin-left: 2px; }
    .env-sub { font-size: 0.78rem; color: var(--muted); }

    .bar-bg {
      height: 6px;
      border-radius: 999px;
      background: rgba(255, 255, 255, 0.08);
      overflow: hidden;
    }
    .bar-fill {
      height: 100%;
      width: 0%;
      border-radius: 999px;
      background: var(--sky);
      transition: width 0.4s ease;
    }

    /* Settings & Calibration */
    .field-block { display: flex; flex-direction: column; gap: 8px; }
    .field-head { display: flex; justify-content: space-between; align-items: center; font-size: 0.84rem; }
    .field-head strong { color: var(--emerald-bright); font-variant-numeric: tabular-nums; }

    input[type="range"] {
      width: 100%;
      accent-color: var(--emerald-bright);
      cursor: pointer;
    }

    .hint { font-size: 0.76rem; color: var(--muted); }

    .two-col {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 10px;
    }

    .inp-group label {
      display: block;
      font-size: 0.74rem;
      color: var(--muted);
      margin-bottom: 4px;
    }

    input[type="number"], select {
      width: 100%;
      background: var(--bg);
      color: var(--text);
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 8px 10px;
      font-size: 0.86rem;
    }

    .divider { height: 1px; background: var(--border); margin: 2px 0; }

    /* Chart */
    .legend {
      display: flex;
      flex-wrap: wrap;
      gap: 12px;
      font-size: 0.76rem;
      color: var(--muted);
    }
    .legend span { display: inline-flex; align-items: center; gap: 5px; }
    .dot { width: 8px; height: 8px; border-radius: 50%; display: inline-block; }

    .chart-wrap {
      position: relative;
      height: 245px;
      width: 100%;
      background: var(--bg);
      border: 1px solid var(--border);
      border-radius: 14px;
      padding: 8px;
    }

    #chart { width: 100%; height: 100%; display: block; }

    /* Events */
    .events {
      list-style: none;
      display: flex;
      flex-direction: column;
      gap: 8px;
      max-height: 210px;
      overflow-y: auto;
    }

    .event-li {
      display: flex;
      align-items: baseline;
      gap: 10px;
      padding: 8px 11px;
      border-radius: 10px;
      background: var(--card-2);
      border-left: 3px solid var(--border);
      font-size: 0.81rem;
    }
    .event-li.ok { border-left-color: var(--emerald-bright); }
    .event-li.warn { border-left-color: var(--amber); }
    .event-li.err { border-left-color: var(--red); }

    .ev-time {
      font-family: ui-monospace, SFMono-Regular, Consolas, monospace;
      font-size: 0.73rem;
      color: var(--muted);
      flex-shrink: 0;
    }

    .toast {
      position: fixed;
      bottom: 18px;
      right: 18px;
      padding: 10px 15px;
      border-radius: 12px;
      background: #102a22;
      border: 1px solid rgba(52, 211, 153, 0.45);
      color: var(--emerald-bright);
      font-size: 0.83rem;
      font-weight: 600;
      box-shadow: var(--shadow);
      opacity: 0;
      transform: translateY(10px);
      pointer-events: none;
      transition: all 0.22s ease;
      z-index: 50;
    }
    .toast.show { opacity: 1; transform: translateY(0); }
  </style>
</head>
<body>
  <div class="shell">
    <header class="topbar">
      <div class="brand">
        <div class="brand-mark" aria-hidden="true">
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.1" stroke-linecap="round" stroke-linejoin="round">
            <path d="M12 2.7l5.5 5.5a7.8 7.8 0 1 1-11 0z"/>
          </svg>
        </div>
        <div>
          <h1>Smart Irrigation</h1>
          <div class="brand-sub">
            <span id="boardTag">ESP Wi-Fi</span>
            <span>AP: <strong style="color:var(--text)">_ESP_</strong></span>
            <span>&middot;</span>
            <span>IP: <strong style="color:var(--text)">192.168.4.1</strong></span>
            <span>&middot;</span>
            <span>DNS Port 53</span>
          </div>
        </div>
      </div>

      <div class="net-chips">
        <span id="connChip" class="chip"><span class="pulse-dot"></span><span id="connText">Connecting...</span></span>
        <span id="clientsChip" class="chip">Clients: 0</span>
        <span id="uptimeChip" class="chip">Uptime: 0s</span>
      </div>
    </header>

    <div id="modeBanner" class="banner">
      <span id="bannerMsg">Preview mode active. Connect to Wi-Fi "_ESP_" and open 192.168.4.1 for live device control.</span>
    </div>

    <main class="grid">
      <!-- Soil Moisture Ring -->
      <section class="card col-4">
        <div class="card-head">
          <span class="card-title">Soil Moisture</span>
          <span id="soilPill" class="pill">--</span>
        </div>

        <div class="gauge-box">
          <svg class="gauge-svg" viewBox="0 0 180 180">
            <circle class="gauge-track" cx="90" cy="90" r="76" />
            <circle id="gaugeArc" class="gauge-arc" cx="90" cy="90" r="76" />
            <circle id="threshMarker" class="thresh-marker" cx="166" cy="90" r="5" />
          </svg>
          <div class="gauge-mid">
            <span id="moistureVal" class="gauge-pct">--%</span>
            <span id="rawVal" class="gauge-adc">ADC: ---- / 4095</span>
          </div>
        </div>

        <div class="meta-row">
          <span>Motor ON if &lt; <strong id="threshEcho">40%</strong></span>
          <span>Motor OFF at <strong id="cutoffEcho">45%</strong></span>
        </div>
      </section>

      <!-- Water Motor & Dual Channel Relay -->
      <section class="card col-4">
        <div class="card-head">
          <span class="card-title">Water Motor (Relay CH1)</span>
          <span id="pumpPill" class="pill">OFF</span>
        </div>

        <div id="motorHero" class="motor-hero">
          <div class="motor-orb" aria-hidden="true">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round">
              <circle cx="12" cy="12" r="3"/>
              <path d="M12 2v4m0 12v4M4.9 4.9l2.8 2.8m8.6 8.6l2.8 2.8M2 12h4m12 0h4M4.9 19.1l2.8-2.8m8.6-8.6l2.8-2.8"/>
            </svg>
          </div>
          <div>
            <div id="motorHeadline" class="motor-title">Motor Idle</div>
            <div id="motorSub" class="motor-desc">Auto rule: turns ON below 40%</div>
          </div>
        </div>

        <div class="segmented" role="group" aria-label="Control Mode">
          <button id="btnAuto" class="seg-btn active" type="button">Auto Rule</button>
          <button id="btnManual" class="seg-btn" type="button">Manual</button>
        </div>

        <div class="btn-row">
          <button id="btnPumpOn" class="btn btn-on" type="button">Turn Motor ON</button>
          <button id="btnPumpOff" class="btn btn-off" type="button">Turn Motor OFF</button>
        </div>

        <div class="aux-row">
          <div>
            <strong style="font-size:0.82rem;">Relay Channel 2 (Aux)</strong>
            <div id="auxPinHint" class="hint">D6 (GPIO 12) &middot; Spare 30A Relay</div>
          </div>
          <label class="switch" aria-label="Toggle Relay Channel 2">
            <input id="auxToggle" type="checkbox" />
            <span class="slider-sw"></span>
          </label>
        </div>
      </section>

      <!-- DHT11 Environment -->
      <section class="card col-4">
        <div class="card-head">
          <span class="card-title">Environment (DHT11)</span>
          <span id="dhtPill" class="pill">Waiting</span>
        </div>

        <div class="env-grid">
          <div class="env-tile">
            <span class="env-lbl">Temperature</span>
            <div>
              <span id="tempC" class="env-val" style="color:#fbbf24">--.-</span><span class="env-unit">&deg;C</span>
            </div>
            <span id="tempF" class="env-sub">--.- &deg;F</span>
          </div>

          <div class="env-tile">
            <span class="env-lbl">Air Humidity</span>
            <div>
              <span id="humVal" class="env-val" style="color:var(--sky)">--.-</span><span class="env-unit">%</span>
            </div>
            <div class="bar-bg"><div id="humBar" class="bar-fill"></div></div>
          </div>
        </div>

        <div class="meta-row">
          <span>Soil: <strong id="pinSoil">A0</strong></span>
          <span>DHT11: <strong id="pinDht">D2</strong></span>
          <span>CH1: <strong id="pinPump">D5</strong></span>
        </div>
      </section>

      <!-- Threshold & Calibration Settings -->
      <section class="card col-5">
        <div class="card-head">
          <span class="card-title">Automation &amp; Calibration</span>
          <span class="pill ok">Flash Saved</span>
        </div>

        <div class="field-block">
          <div class="field-head">
            <label for="threshSlider">Turn Motor ON if Moisture &lt;</label>
            <strong id="threshLabel">40%</strong>
          </div>
          <input id="threshSlider" type="range" min="5" max="95" value="40" />
        </div>

        <div class="two-col">
          <div class="inp-group">
            <label for="hystSelect">Stop Hysteresis</label>
            <select id="hystSelect">
              <option value="0">0% (Exact cutoff)</option>
              <option value="3">+3%</option>
              <option value="5" selected>+5% (Recommended)</option>
              <option value="10">+10%</option>
            </select>
          </div>
          <div class="inp-group">
            <label for="relayLogic">Relay Trigger</label>
            <select id="relayLogic">
              <option value="1" selected>Active-LOW (SRD-05VDC)</option>
              <option value="0">Active-HIGH</option>
            </select>
          </div>
        </div>

        <button id="saveSettingsBtn" class="btn btn-primary" type="button">Save Rule to Flash</button>

        <div class="divider"></div>

        <div class="two-col">
          <div class="inp-group">
            <label for="dryInp">Dry 0% (ADC 0&ndash;<span id="adcMaxDry">1023</span>)</label>
            <input id="dryInp" type="number" min="0" max="4095" value="880" />
          </div>
          <div class="inp-group">
            <label for="wetInp">Wet 100% (ADC 0&ndash;<span id="adcMaxWet">1023</span>)</label>
            <input id="wetInp" type="number" min="0" max="4095" value="360" />
          </div>
        </div>

        <div class="two-col" style="grid-template-columns:1fr 1fr 1fr;">
          <button id="capDryBtn" class="btn btn-subtle" type="button">Use = Dry</button>
          <button id="capWetBtn" class="btn btn-subtle" type="button">Use = Wet</button>
          <button id="applyCalBtn" class="btn btn-subtle" type="button" style="border-color:rgba(52,211,153,0.4);color:var(--emerald-bright)">Save Cal</button>
        </div>
      </section>

      <!-- Live History Chart -->
      <section class="card col-7">
        <div class="card-head">
          <span class="card-title">Live Telemetry</span>
          <div class="legend">
            <span><i class="dot" style="background:var(--emerald-bright)"></i>Moisture %</span>
            <span><i class="dot" style="background:var(--sky)"></i>Humidity %</span>
            <span><i class="dot" style="background:#fbbf24"></i>Temp &deg;C</span>
            <span><i class="dot" style="background:rgba(16,185,129,0.5)"></i>Motor ON</span>
          </div>
        </div>
        <div class="chart-wrap">
          <canvas id="chart"></canvas>
        </div>
      </section>

      <!-- Activity Feed -->
      <section class="card col-12">
        <div class="card-head">
          <span class="card-title">Activity Log</span>
          <span class="pill">Live</span>
        </div>
      <ul id="eventList" class="events">
        <li class="event-li"><span class="ev-time">--:--:--</span><span>Connecting to telemetry...</span></li>
      </ul>
      </section>
    </main>
  </div>

  <div id="toast" class="toast">Saved</div>

  <script>
    const CIRC = 2 * Math.PI * 76;
    const $ = (id) => document.getElementById(id);

    const ui = {
      boardTag: $("boardTag"),
      connChip: $("connChip"), connText: $("connText"),
      clientsChip: $("clientsChip"), uptimeChip: $("uptimeChip"),
      modeBanner: $("modeBanner"), bannerMsg: $("bannerMsg"),
      soilPill: $("soilPill"), gaugeArc: $("gaugeArc"), threshMarker: $("threshMarker"),
      moistureVal: $("moistureVal"), rawVal: $("rawVal"),
      threshEcho: $("threshEcho"), cutoffEcho: $("cutoffEcho"),
      pumpPill: $("pumpPill"), motorHero: $("motorHero"),
      motorHeadline: $("motorHeadline"), motorSub: $("motorSub"),
      btnAuto: $("btnAuto"), btnManual: $("btnManual"),
      btnPumpOn: $("btnPumpOn"), btnPumpOff: $("btnPumpOff"),
      auxToggle: $("auxToggle"), auxPinHint: $("auxPinHint"),
      dhtPill: $("dhtPill"), tempC: $("tempC"), tempF: $("tempF"),
      humVal: $("humVal"), humBar: $("humBar"),
      pinSoil: $("pinSoil"), pinDht: $("pinDht"), pinPump: $("pinPump"),
      threshSlider: $("threshSlider"), threshLabel: $("threshLabel"),
      hystSelect: $("hystSelect"), relayLogic: $("relayLogic"),
      saveSettingsBtn: $("saveSettingsBtn"),
      dryInp: $("dryInp"), wetInp: $("wetInp"),
      adcMaxDry: $("adcMaxDry"), adcMaxWet: $("adcMaxWet"),
      capDryBtn: $("capDryBtn"), capWetBtn: $("capWetBtn"), applyCalBtn: $("applyCalBtn"),
      chart: $("chart"), eventList: $("eventList"), toast: $("toast")
    };

    let state = null;
    let editingThreshold = false;
    let editingCal = false;
    let demoMode = location.protocol === "file:";
    let demoState = {
      board: "ESP8266", adcMax: 1023,
      moisture: 44, moistureRaw: 650, temp: 26.4, humidity: 58.0, dhtOk: true,
      pump: false, aux: false, mode: "auto", threshold: 40, hysteresis: 5,
      relayActiveLow: 1, dryRaw: 880, wetRaw: 360, uptime: 12, clients: 1,
      history: [], events: [{ t: 10, lvl: "ok", msg: "Preview simulator ready" }]
    };

    function showToast(msg) {
      ui.toast.textContent = msg;
      ui.toast.classList.add("show");
      clearTimeout(showToast._t);
      showToast._t = setTimeout(() => ui.toast.classList.remove("show"), 2200);
    }

    function fmtUptime(s) {
      s = Number(s || 0);
      if (s < 60) return `${s}s`;
      const m = Math.floor(s / 60);
      if (m < 60) return `${m}m ${s % 60}s`;
      return `${Math.floor(m / 60)}h ${m % 60}m`;
    }

    function fmtEventTime(uptimeSec, totalUptime) {
      const ago = Math.max(0, Number(totalUptime || 0) - Number(uptimeSec || 0));
      const d = new Date(Date.now() - ago * 1000);
      return d.toTimeString().slice(0, 8);
    }

    function renderGauge(pct, thresh, raw, adcMax) {
      const clamped = Math.max(0, Math.min(100, Number(pct || 0)));
      ui.gaugeArc.style.strokeDashoffset = (CIRC * (1 - clamped / 100)).toFixed(2);

      let color = "#34d399", label = "Optimal", cls = "pill ok";
      if (clamped < thresh) {
        color = "#f87171"; label = "Dry Â· Needs Water"; cls = "pill dry";
      } else if (clamped >= 78) {
        color = "#38bdf8"; label = "Wet"; cls = "pill wet";
      }
      ui.gaugeArc.style.stroke = color;
      ui.moistureVal.textContent = `${clamped}%`;
      ui.rawVal.textContent = `ADC: ${raw ?? "----"} / ${adcMax || 1023}`;
      ui.soilPill.textContent = label;
      ui.soilPill.className = cls;

      // Position threshold marker dot on circle (center 90,90 radius 76, SVG is rotated -90deg)
      const rad = (Math.max(0, Math.min(100, thresh)) / 100) * Math.PI * 2;
      const x = 90 + 76 * Math.cos(rad);
      const y = 90 + 76 * Math.sin(rad);
      ui.threshMarker.setAttribute("cx", x.toFixed(1));
      ui.threshMarker.setAttribute("cy", y.toFixed(1));
    }

    function renderChart(history, threshold) {
      const canvas = ui.chart;
      const box = canvas.parentElement.getBoundingClientRect();
      const dpr = window.devicePixelRatio || 1;
      const w = Math.max(260, Math.floor(box.width - 16));
      const h = Math.max(170, Math.floor(box.height - 16));
      if (canvas.width !== w * dpr || canvas.height !== h * dpr) {
        canvas.width = w * dpr;
        canvas.height = h * dpr;
      }

      const ctx = canvas.getContext("2d");
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      ctx.clearRect(0, 0, w, h);

      const pL = 32, pR = 10, pT = 10, pB = 22;
      const pw = w - pL - pR, ph = h - pT - pB;

      ctx.strokeStyle = "rgba(142, 167, 157, 0.16)";
      ctx.fillStyle = "#8ea79d";
      ctx.font = "11px sans-serif";
      ctx.lineWidth = 1;

      for (let v = 0; v <= 100; v += 25) {
        const y = pT + ph - (v / 100) * ph;
        ctx.beginPath();
        ctx.moveTo(pL, y);
        ctx.lineTo(pL + pw, y);
        ctx.stroke();
        ctx.fillText(String(v), 4, y + 4);
      }

      // Dashed threshold line
      const ty = pT + ph - (Math.min(100, Math.max(0, threshold)) / 100) * ph;
      ctx.save();
      ctx.setLineDash([5, 5]);
      ctx.strokeStyle = "rgba(248, 113, 113, 0.55)";
      ctx.beginPath();
      ctx.moveTo(pL, ty);
      ctx.lineTo(pL + pw, ty);
      ctx.stroke();
      ctx.restore();

      if (!history || history.length < 2) {
        ctx.fillStyle = "#8ea79d";
        ctx.fillText("Collecting live points...", pL + 16, pT + ph / 2);
        return;
      }

      const step = pw / Math.max(1, history.length - 1);

      // Pump ON shading
      ctx.fillStyle = "rgba(16, 185, 129, 0.15)";
      history.forEach((pt, i) => {
        if (pt.p) {
          const x = pL + i * step;
          ctx.fillRect(x - step * 0.5, pT, Math.max(2, step), ph);
        }
      });

      const line = (key, color) => {
        ctx.beginPath();
        ctx.strokeStyle = color;
        ctx.lineWidth = 2.2;
        history.forEach((pt, i) => {
          const val = Math.max(0, Math.min(100, Number(pt[key] || 0)));
          const x = pL + i * step;
          const y = pT + ph - (val / 100) * ph;
          if (i === 0) ctx.moveTo(x, y);
          else ctx.lineTo(x, y);
        });
        ctx.stroke();
      };

      line("m", "#34d399");
      line("h", "#38bdf8");
      line("t", "#fbbf24");

      ctx.fillStyle = "#8ea79d";
      ctx.font = "10px monospace";
      ctx.fillText(`-${history.length}s`, pL, h - 5);
      ctx.fillText("Now", pL + pw - 22, h - 5);
    }

    function render(d) {
      state = d;
      const board = d.board || "ESP8266";
      const adcMax = Number(d.adcMax || (board === "ESP32" ? 4095 : 1023));
      ui.boardTag.textContent = `${board} Wi-Fi`;

      if (board === "ESP32") {
        ui.pinSoil.textContent = "GPIO 34";
        ui.pinDht.textContent = "GPIO 27";
        ui.pinPump.textContent = "GPIO 26";
        ui.auxPinHint.textContent = "GPIO 25 \u00B7 Spare 30A Relay";
      } else {
        ui.pinSoil.textContent = "A0";
        ui.pinDht.textContent = "D2 (GPIO 4)";
        ui.pinPump.textContent = "D5 (GPIO 14)";
        ui.auxPinHint.textContent = "D6 (GPIO 12) \u00B7 Spare 30A Relay";
      }

      if (demoMode) {
        ui.connChip.className = "chip warn";
        ui.connText.textContent = "Preview Mode";
        ui.modeBanner.classList.add("show");
      } else {
        ui.connChip.className = "chip live";
        ui.connText.textContent = `${board} Online`;
        ui.modeBanner.classList.remove("show");
      }

      ui.clientsChip.textContent = `Clients: ${d.clients ?? 1}`;
      ui.uptimeChip.textContent = `Uptime: ${fmtUptime(d.uptime)}`;

      const th = Number(d.threshold ?? 40);
      const hy = Number(d.hysteresis ?? 5);
      const cut = Math.min(100, th + hy);

      renderGauge(d.moisture, th, d.moistureRaw, adcMax);
      ui.threshEcho.textContent = `${th}%`;
      ui.cutoffEcho.textContent = `${cut}%`;
      ui.adcMaxDry.textContent = String(adcMax);
      ui.adcMaxWet.textContent = String(adcMax);
      ui.dryInp.max = String(adcMax);
      ui.wetInp.max = String(adcMax);

      // Motor & Relay
      const pumpOn = Boolean(d.pump);
      const isAuto = d.mode === "auto";
      ui.pumpPill.textContent = pumpOn ? "RUNNING" : "OFF";
      ui.pumpPill.className = pumpOn ? "pill ok" : "pill";
      ui.motorHero.className = `motor-hero ${pumpOn ? "on" : ""}`;
      ui.motorHeadline.textContent = pumpOn ? "Water Motor ON" : "Motor Idle";
      ui.motorSub.textContent = isAuto
        ? (pumpOn ? `Auto watering until moisture >= ${cut}%` : `Auto rule: turns ON when moisture < ${th}%`)
        : "Manual override active";

      ui.btnAuto.classList.toggle("active", isAuto);
      ui.btnManual.classList.toggle("active", !isAuto);
      ui.auxToggle.checked = Boolean(d.aux);

      // DHT11
      if (d.dhtOk) {
        ui.dhtPill.textContent = "DHT11 OK";
        ui.dhtPill.className = "pill ok";
        const tc = Number(d.temp || 0);
        const hu = Number(d.humidity || 0);
        ui.tempC.textContent = tc.toFixed(1);
        ui.tempF.textContent = `${(tc * 1.8 + 32).toFixed(1)} \u00B0F`;
        ui.humVal.textContent = hu.toFixed(1);
        ui.humBar.style.width = `${Math.max(0, Math.min(100, hu))}%`;
      } else {
        ui.dhtPill.textContent = board === "ESP32" ? "Check GPIO 27" : "Check D2 (GPIO 4)";
        ui.dhtPill.className = "pill warn";
        ui.tempC.textContent = "--.-";
        ui.tempF.textContent = "--.- \u00B0F";
        ui.humVal.textContent = "--.-";
        ui.humBar.style.width = "0%";
      }

      if (!editingThreshold) {
        ui.threshSlider.value = th;
        ui.threshLabel.textContent = `${th}%`;
        ui.hystSelect.value = String(hy);
        ui.relayLogic.value = String(d.relayActiveLow ? 1 : 0);
      }

      if (!editingCal) {
        ui.dryInp.value = d.dryRaw ?? 3200;
        ui.wetInp.value = d.wetRaw ?? 1350;
      }

      renderChart(d.history || [], th);

      const evs = d.events || [];
      if (evs.length === 0) {
        ui.eventList.innerHTML = `<li class="event-li"><span class="ev-time">--:--:--</span><span>No events recorded yet.</span></li>`;
      } else {
        ui.eventList.innerHTML = evs.map((e) =>
          `<li class="event-li ${e.lvl || ""}"><span class="ev-time">${fmtEventTime(e.t, d.uptime)}</span><span>${e.msg}</span></li>`
        ).join("");
      }
    }

    async function sendAction(path, params) {
      if (demoMode) {
        handleDemoAction(path, params);
        render(demoState);
        return;
      }
      const body = new URLSearchParams(params);
      try {
        const res = await fetch(path, {
          method: "POST",
          headers: { "Content-Type": "application/x-www-form-urlencoded" },
          body
        });
        if (res.ok) {
          const data = await res.json();
          render(data);
        }
      } catch (err) {
        ui.connChip.className = "chip err";
        ui.connText.textContent = "Reconnecting...";
      }
    }

    function stepDemo() {
      demoState.uptime += 1;
      const drift = demoState.pump ? 2.4 : -0.8;
      demoState.moisture = Math.round(Math.max(8, Math.min(95, demoState.moisture + drift + (Math.random() - 0.5) * 1.4)));
      demoState.moistureRaw = Math.round(demoState.dryRaw - (demoState.moisture / 100) * (demoState.dryRaw - demoState.wetRaw));
      demoState.temp = Number((25.8 + Math.sin(demoState.uptime / 18) * 1.2).toFixed(1));
      demoState.humidity = Number((57 + Math.cos(demoState.uptime / 14) * 3.5).toFixed(1));

      if (demoState.mode === "auto") {
        const cut = Math.min(100, demoState.threshold + demoState.hysteresis);
        if (!demoState.pump && demoState.moisture < demoState.threshold) {
          demoState.pump = true;
          demoState.events.unshift({ t: demoState.uptime, lvl: "ok", msg: `Auto: Moisture ${demoState.moisture}% < ${demoState.threshold}% -> Motor ON` });
        } else if (demoState.pump && demoState.moisture >= cut) {
          demoState.pump = false;
          demoState.events.unshift({ t: demoState.uptime, lvl: "", msg: `Auto: Moisture ${demoState.moisture}% >= ${cut}% -> Motor OFF` });
        }
      }
      demoState.history.push({ m: demoState.moisture, t: demoState.temp, h: demoState.humidity, p: demoState.pump ? 1 : 0 });
      if (demoState.history.length > 60) demoState.history.shift();
      if (demoState.events.length > 20) demoState.events.length = 20;
    }

    function handleDemoAction(path, p) {
      if (path === "/api/mode") {
        demoState.mode = p.mode;
        demoState.events.unshift({ t: demoState.uptime, lvl: "", msg: `Switched to ${p.mode.toUpperCase()} mode` });
      } else if (path === "/api/pump") {
        demoState.mode = "manual";
        demoState.pump = p.state === "on";
        demoState.events.unshift({ t: demoState.uptime, lvl: demoState.pump ? "ok" : "", msg: `Manual: Motor turned ${demoState.pump ? "ON" : "OFF"}` });
      } else if (path === "/api/aux") {
        demoState.aux = p.state === "on";
        demoState.events.unshift({ t: demoState.uptime, lvl: "", msg: `Aux Relay CH2 -> ${demoState.aux ? "ON" : "OFF"}` });
      } else if (path === "/api/settings") {
        if (p.threshold !== undefined) demoState.threshold = Number(p.threshold);
        if (p.hysteresis !== undefined) demoState.hysteresis = Number(p.hysteresis);
        if (p.relayActiveLow !== undefined) demoState.relayActiveLow = Number(p.relayActiveLow);
        if (p.dryRaw !== undefined) demoState.dryRaw = Number(p.dryRaw);
        if (p.wetRaw !== undefined) demoState.wetRaw = Number(p.wetRaw);
        demoState.events.unshift({ t: demoState.uptime, lvl: "ok", msg: "Settings updated (Preview)" });
      }
    }

    async function poll() {
      if (demoMode) {
        stepDemo();
        render(demoState);
        return;
      }
      try {
        const res = await fetch("/api/state", { cache: "no-store" });
        if (res.ok) {
          render(await res.json());
        }
      } catch (err) {
        ui.connChip.className = "chip err";
        ui.connText.textContent = "Disconnected";
        ui.bannerMsg.textContent = "Lost connection to 192.168.4.1. Check Wi-Fi '_ESP_'.";
        ui.modeBanner.classList.add("show");
      }
    }

    ui.btnAuto.addEventListener("click", () => sendAction("/api/mode", { mode: "auto" }));
    ui.btnManual.addEventListener("click", () => sendAction("/api/mode", { mode: "manual" }));
    ui.btnPumpOn.addEventListener("click", () => sendAction("/api/pump", { state: "on" }));
    ui.btnPumpOff.addEventListener("click", () => sendAction("/api/pump", { state: "off" }));
    ui.auxToggle.addEventListener("change", () => sendAction("/api/aux", { state: ui.auxToggle.checked ? "on" : "off" }));

    ui.threshSlider.addEventListener("input", () => {
      editingThreshold = true;
      ui.threshLabel.textContent = `${ui.threshSlider.value}%`;
    });
    ui.threshSlider.addEventListener("change", () => { editingThreshold = false; });
    ui.hystSelect.addEventListener("focus", () => { editingThreshold = true; });
    ui.hystSelect.addEventListener("blur", () => { editingThreshold = false; });
    ui.relayLogic.addEventListener("focus", () => { editingThreshold = true; });
    ui.relayLogic.addEventListener("blur", () => { editingThreshold = false; });

    ui.saveSettingsBtn.addEventListener("click", async () => {
      editingThreshold = false;
      await sendAction("/api/settings", {
        threshold: ui.threshSlider.value,
        hysteresis: ui.hystSelect.value,
        relayActiveLow: ui.relayLogic.value
      });
      showToast("Automation settings saved!");
    });

    [ui.dryInp, ui.wetInp].forEach((el) => {
      el.addEventListener("focus", () => { editingCal = true; });
      el.addEventListener("blur", () => { editingCal = false; });
    });

    ui.capDryBtn.addEventListener("click", () => {
      if (state?.moistureRaw !== undefined) {
        ui.dryInp.value = state.moistureRaw;
        showToast(`Dry ADC captured: ${state.moistureRaw}`);
      }
    });
    ui.capWetBtn.addEventListener("click", () => {
      if (state?.moistureRaw !== undefined) {
        ui.wetInp.value = state.moistureRaw;
        showToast(`Wet ADC captured: ${state.moistureRaw}`);
      }
    });
    ui.applyCalBtn.addEventListener("click", async () => {
      editingCal = false;
      const dryRaw = parseInt(ui.dryInp.value, 10);
      const wetRaw = parseInt(ui.wetInp.value, 10);
      if (isNaN(dryRaw) || isNaN(wetRaw) || dryRaw === wetRaw) {
        showToast("Dry and Wet ADC values must differ!");
        return;
      }
      await sendAction("/api/settings", { dryRaw, wetRaw });
      showToast("Calibration saved!");
    });

    window.addEventListener("resize", () => {
      if (state) renderChart(state.history || [], state.threshold ?? 40);
    });

    poll();
    setInterval(poll, 1000);
  </script>
</body>
</html>

)rawliteral";

#endif
