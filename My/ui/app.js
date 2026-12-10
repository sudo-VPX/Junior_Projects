(() => {
  "use strict";

  const THEMES = {
    emerald: {
      accent: "#22d38a",
      bright: "#5efcb8",
      grid: "rgba(34, 211, 138, 0.22)",
      gridSub: "rgba(34, 211, 138, 0.10)",
      label: "rgba(167, 243, 208, 0.72)",
      sweepRgb: "34, 211, 138",
    },
    amber: {
      accent: "#f59e0b",
      bright: "#fcd34d",
      grid: "rgba(245, 158, 11, 0.24)",
      gridSub: "rgba(245, 158, 11, 0.11)",
      label: "rgba(253, 230, 138, 0.74)",
      sweepRgb: "245, 158, 11",
    },
    cyan: {
      accent: "#38bdf8",
      bright: "#7dd3fc",
      grid: "rgba(56, 189, 248, 0.24)",
      gridSub: "rgba(56, 189, 248, 0.11)",
      label: "rgba(186, 230, 253, 0.74)",
      sweepRgb: "56, 189, 248",
    },
  };

  const state = {
    connected: false,
    simulating: false,
    paused: false,
    manualAim: false,
    theme: "emerald",
    maxRange: 40,
    alertRange: 20,
    flipHorizontal: false,
    audioEnabled: true,
    speed: "NORMAL",
    minAngle: 15,
    maxAngle: 165,

    currentAngle: 90,
    currentDistance: -1,
    sweepDir: 1,
    trail: [], // { angle, ts }
    blips: new Map(), // integer angle -> { angle, distance, ts }
    cursorAngle: null,
    cursorDist: null,

    readingTimestamps: [],
    lastPingTs: 0,
    lastLogTs: 0,
    simLastFrame: 0,
  };

  // DOM Elements
  const canvas = document.getElementById("radarCanvas");
  const ctx = canvas.getContext("2d");

  const elStatusBadge = document.getElementById("statusBadge");
  const elStatusText = document.getElementById("statusText");
  const elValAngle = document.getElementById("valAngle");
  const elValDistance = document.getElementById("valDistance");
  const elValClosest = document.getElementById("valClosest");
  const elValStatus = document.getElementById("valStatus");
  const elCursorReadout = document.getElementById("cursorReadout");
  const elFpsReadout = document.getElementById("fpsReadout");

  const selectPort = document.getElementById("selectPort");
  const selectBaud = document.getElementById("selectBaud");
  const btnRefreshPorts = document.getElementById("btnRefreshPorts");
  const btnConnect = document.getElementById("btnConnect");
  const serialNote = document.getElementById("serialNote");

  const btnSimulate = document.getElementById("btnSimulate");
  const btnAudio = document.getElementById("btnAudio");
  const audioIcon = document.getElementById("audioIcon");
  const audioLabel = document.getElementById("audioLabel");
  const btnSnapshot = document.getElementById("btnSnapshot");
  const btnPause = document.getElementById("btnPause");

  const speedGroup = document.getElementById("speedGroup");
  const arcGroup = document.getElementById("arcGroup");
  const manualAngleSlider = document.getElementById("manualAngleSlider");
  const manualAngleLabel = document.getElementById("manualAngleLabel");
  const btnAutoSweep = document.getElementById("btnAutoSweep");

  const selectMaxRange = document.getElementById("selectMaxRange");
  const alertRangeSlider = document.getElementById("alertRangeSlider");
  const alertRangeLabel = document.getElementById("alertRangeLabel");
  const chkFlip = document.getElementById("chkFlip");
  const themeGroup = document.getElementById("themeGroup");
  const btnClearBlips = document.getElementById("btnClearBlips");

  const logList = document.getElementById("logList");
  const btnClearLog = document.getElementById("btnClearLog");

  const wiringModal = document.getElementById("wiringModal");
  const btnWiring = document.getElementById("btnWiring");
  const btnCloseWiring = document.getElementById("btnCloseWiring");
  const wiringBackdrop = document.getElementById("wiringBackdrop");
  const btnOpenSketch = document.getElementById("btnOpenSketch");
  const btnOpenFolder = document.getElementById("btnOpenFolder");
  const toastEl = document.getElementById("toast");

  let audioCtx = null;
  let toastTimer = null;

  function showToast(msg) {
    toastEl.textContent = msg;
    toastEl.classList.remove("hidden");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => toastEl.classList.add("hidden"), 2600);
  }

  function hasApi() {
    return Boolean(window.pywebview && window.pywebview.api);
  }

  function playAlertPing(distance) {
    if (!state.audioEnabled) return;
    const now = performance.now();
    if (now - state.lastPingTs < 380) return;
    state.lastPingTs = now;

    try {
      if (!audioCtx) {
        audioCtx = new (window.AudioContext || window.webkitAudioContext)();
      }
      if (audioCtx.state === "suspended") {
        audioCtx.resume();
      }
      const osc = audioCtx.createOscillator();
      const gain = audioCtx.createGain();
      const ratio = Math.max(0, Math.min(1, 1 - distance / state.alertRange));
      osc.type = "sine";
      osc.frequency.setValueAtTime(760 + ratio * 520, audioCtx.currentTime);
      gain.gain.setValueAtTime(0.08, audioCtx.currentTime);
      gain.gain.exponentialRampToValueAtTime(0.001, audioCtx.currentTime + 0.14);
      osc.connect(gain);
      gain.connect(audioCtx.destination);
      osc.start();
      osc.stop(audioCtx.currentTime + 0.15);
    } catch (_) {
      // Ignore audio autoplay errors before first user gesture
    }
  }

  function appendLog(angle, distance, isDanger) {
    const now = performance.now();
    if (now - state.lastLogTs < 450) return;
    state.lastLogTs = now;

    const empty = logList.querySelector(".log-empty");
    if (empty) empty.remove();

    const item = document.createElement("div");
    item.className = "log-item" + (isDanger ? " danger" : "");
    const t = new Date().toLocaleTimeString([], { hour12: false });
    item.innerHTML = `<span class="log-time">${t}</span><span>${Math.round(angle)}° • ${distance.toFixed(1)} cm</span>`;
    logList.prepend(item);

    while (logList.children.length > 40) {
      logList.removeChild(logList.lastElementChild);
    }
  }

  function updateStatusBadge() {
    elStatusBadge.classList.remove("status-idle", "status-live", "status-sim");
    if (state.connected) {
      elStatusBadge.classList.add("status-live");
      elStatusText.textContent = `LIVE: ${selectPort.value}`;
      btnConnect.textContent = "Disconnect";
      btnConnect.classList.remove("btn-primary");
      btnConnect.classList.add("btn-danger");
    } else if (state.simulating) {
      elStatusBadge.classList.add("status-sim");
      elStatusText.textContent = "SIMULATION";
      btnConnect.textContent = "Connect";
      btnConnect.classList.add("btn-primary");
      btnConnect.classList.remove("btn-danger");
    } else {
      elStatusBadge.classList.add("status-idle");
      elStatusText.textContent = "DISCONNECTED";
      btnConnect.textContent = "Connect";
      btnConnect.classList.add("btn-primary");
      btnConnect.classList.remove("btn-danger");
    }
  }

  function ingestReading(angle, distance) {
    const now = performance.now();
    const clampedAngle = Math.max(0, Math.min(180, Number(angle)));
    const dist = Number(distance);

    state.currentAngle = clampedAngle;
    state.currentDistance = dist;

    state.trail.push({ angle: clampedAngle, ts: now });
    if (state.trail.length > 48) {
      state.trail.shift();
    }

    const intAngle = Math.round(clampedAngle);
    if (dist > 0 && dist <= state.maxRange) {
      state.blips.set(intAngle, { angle: clampedAngle, distance: dist, ts: now });
      const isDanger = dist <= state.alertRange;
      if (isDanger) {
        playAlertPing(dist);
        appendLog(clampedAngle, dist, true);
      } else {
        appendLog(clampedAngle, dist, false);
      }
    } else {
      // Clear stale blip right under the live beam if air is now clear
      const prev = state.blips.get(intAngle);
      if (prev && now - prev.ts > 220) {
        state.blips.delete(intAngle);
      }
    }

    state.readingTimestamps.push(now);
    while (state.readingTimestamps.length && now - state.readingTimestamps[0] > 1000) {
      state.readingTimestamps.shift();
    }

    updateTelemetryUI();
  }

  function updateTelemetryUI() {
    elValAngle.textContent = `${String(Math.round(state.currentAngle)).padStart(3, "0")}°`;
    const valid = state.currentDistance > 0 && state.currentDistance <= state.maxRange;
    elValDistance.textContent = valid ? `${state.currentDistance.toFixed(1)} cm` : "CLEAR";

    const now = performance.now();
    let closest = Infinity;
    for (const [key, b] of state.blips.entries()) {
      if (now - b.ts > 2400) {
        state.blips.delete(key);
        continue;
      }
      if (b.distance < closest) closest = b.distance;
    }

    elValClosest.textContent = Number.isFinite(closest) ? `${closest.toFixed(1)} cm` : "-- cm";

    elValStatus.classList.remove("alert");
    if (!state.connected && !state.simulating) {
      elValStatus.textContent = "STANDBY";
    } else if (state.paused) {
      elValStatus.textContent = state.manualAim ? "MANUAL AIM" : "PAUSED";
    } else if (valid && state.currentDistance <= state.alertRange) {
      elValStatus.textContent = "PROXIMITY ALERT";
      elValStatus.classList.add("alert");
    } else if (valid) {
      elValStatus.textContent = "OBJECT DETECTED";
    } else {
      elValStatus.textContent = "SECTOR CLEAR";
    }

    elFpsReadout.textContent = `RATE: ${state.readingTimestamps.length} Hz`;
  }

  // Expose callbacks for Python PyWebView bridge
  window.onSerialReading = (angle, distance) => {
    ingestReading(angle, distance);
  };

  window.onSerialStatus = (connected, message) => {
    state.connected = Boolean(connected);
    if (state.connected && state.simulating) {
      state.simulating = false;
      btnSimulate.classList.remove("active");
    }
    if (message) {
      serialNote.textContent = message;
    }
    updateStatusBadge();
    updateTelemetryUI();
  };

  // Canvas Geometry & Rendering
  function getRadarGeometry() {
    const rect = canvas.getBoundingClientRect();
    const w = rect.width;
    const h = rect.height;
    const padX = 46;
    const padTop = 36;
    const padBottom = 34;
    const maxRByW = (w - padX * 2) / 2;
    const maxRByH = h - padTop - padBottom;
    const radius = Math.max(80, Math.min(maxRByW, maxRByH));
    const cx = w / 2;
    const cy = Math.min(h - padBottom, (h + radius) / 2 - 4);
    return { w, h, cx, cy, radius };
  }

  function displayDeg(deg) {
    return state.flipHorizontal ? 180 - deg : deg;
  }

  function degToCanvasRad(deg) {
    return (-displayDeg(deg) * Math.PI) / 180;
  }

  function resizeCanvas() {
    const dpr = window.devicePixelRatio || 1;
    const rect = canvas.getBoundingClientRect();
    canvas.width = Math.max(1, Math.floor(rect.width * dpr));
    canvas.height = Math.max(1, Math.floor(rect.height * dpr));
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  }

  function drawRadar(now) {
    const theme = THEMES[state.theme] || THEMES.emerald;
    const { w, h, cx, cy, radius } = getRadarGeometry();

    ctx.clearRect(0, 0, w, h);

    // Subtle radial backdrop inside semicircle
    ctx.save();
    ctx.beginPath();
    ctx.arc(cx, cy, radius, Math.PI, 0, false);
    ctx.closePath();
    const bgGrad = ctx.createRadialGradient(cx, cy, 4, cx, cy, radius);
    bgGrad.addColorStop(0, `rgba(${theme.sweepRgb}, 0.08)`);
    bgGrad.addColorStop(1, "rgba(0, 0, 0, 0.25)");
    ctx.fillStyle = bgGrad;
    ctx.fill();
    ctx.restore();

    // Concentric Range Rings (4 divisions)
    const rings = 4;
    ctx.font = '11px "Cascadia Mono", Consolas, monospace';
    for (let i = 1; i <= rings; i++) {
      const r = (radius * i) / rings;
      ctx.beginPath();
      ctx.arc(cx, cy, r, Math.PI, 0, false);
      ctx.strokeStyle = i === rings ? theme.bright : theme.grid;
      ctx.lineWidth = i === rings ? 1.5 : 1;
      ctx.stroke();

      const distLabel = `${Math.round((state.maxRange * i) / rings)} cm`;
      ctx.fillStyle = theme.label;
      ctx.textAlign = "center";
      ctx.fillText(distLabel, cx + 2, cy - r + 13);
    }

    // Proximity Alert Zone Arc (dashed red)
    if (state.alertRange > 0 && state.alertRange < state.maxRange) {
      const alertR = (state.alertRange / state.maxRange) * radius;
      ctx.save();
      ctx.setLineDash([6, 5]);
      ctx.beginPath();
      ctx.arc(cx, cy, alertR, Math.PI, 0, false);
      ctx.strokeStyle = "rgba(255, 77, 90, 0.55)";
      ctx.lineWidth = 1.3;
      ctx.stroke();
      ctx.restore();
    }

    // Outer Bezel Tick Marks (every 5°)
    for (let d = 0; d <= 180; d += 5) {
      const rad = (-d * Math.PI) / 180;
      const isMajor = d % 30 === 0;
      const isMid = d % 15 === 0;
      const inner = radius - (isMajor ? 10 : isMid ? 6 : 3);
      ctx.beginPath();
      ctx.moveTo(cx + Math.cos(rad) * inner, cy + Math.sin(rad) * inner);
      ctx.lineTo(cx + Math.cos(rad) * radius, cy + Math.sin(rad) * radius);
      ctx.strokeStyle = isMajor ? theme.bright : theme.grid;
      ctx.lineWidth = isMajor ? 1.4 : 1;
      ctx.stroke();
    }

    // Radial Angle Spokes & Degree Labels (every 30°)
    for (let d = 0; d <= 180; d += 30) {
      const rad = degToCanvasRad(d);
      const xEnd = cx + Math.cos(rad) * radius;
      const yEnd = cy + Math.sin(rad) * radius;

      ctx.beginPath();
      ctx.moveTo(cx, cy);
      ctx.lineTo(xEnd, yEnd);
      ctx.strokeStyle = d === 0 || d === 180 ? theme.grid : theme.gridSub;
      ctx.lineWidth = 1;
      ctx.stroke();

      const lx = cx + Math.cos(rad) * (radius + 18);
      const ly = cy + Math.sin(rad) * (radius + 15);
      ctx.fillStyle = theme.label;
      ctx.textAlign = "center";
      ctx.textBaseline = "middle";
      ctx.fillText(`${d}°`, lx, ly);
    }

    // Base Horizon Line
    ctx.beginPath();
    ctx.moveTo(cx - radius - 8, cy);
    ctx.lineTo(cx + radius + 8, cy);
    ctx.strokeStyle = theme.grid;
    ctx.lineWidth = 1.4;
    ctx.stroke();

    // Sweep Afterglow Trail
    const trailCutoff = 550;
    state.trail = state.trail.filter((pt) => now - pt.ts <= trailCutoff);
    for (let i = 1; i < state.trail.length; i++) {
      const prev = state.trail[i - 1];
      const curr = state.trail[i];
      const age = now - curr.ts;
      const alpha = Math.max(0, 1 - age / trailCutoff) * 0.28;
      if (Math.abs(curr.angle - prev.angle) > 15) continue;

      const a1 = degToCanvasRad(prev.angle);
      const a2 = degToCanvasRad(curr.angle);
      ctx.beginPath();
      ctx.moveTo(cx, cy);
      ctx.arc(cx, cy, radius, Math.min(a1, a2), Math.max(a1, a2), false);
      ctx.closePath();
      ctx.fillStyle = `rgba(${theme.sweepRgb}, ${alpha.toFixed(3)})`;
      ctx.fill();
    }

    // Object Blips & Contour Lines
    const activeBlips = [];
    for (const [key, b] of state.blips.entries()) {
      const age = now - b.ts;
      if (age > 2400) {
        state.blips.delete(key);
        continue;
      }
      if (b.distance > state.maxRange) continue;
      const r = (b.distance / state.maxRange) * radius;
      const rad = degToCanvasRad(b.angle);
      const x = cx + Math.cos(rad) * r;
      const y = cy + Math.sin(rad) * r;
      const alpha = Math.max(0, 1 - age / 2400);
      const isDanger = b.distance <= state.alertRange;
      activeBlips.push({ ...b, x, y, alpha, isDanger });
    }

    activeBlips.sort((a, b) => a.angle - b.angle);

    // Connect adjacent echoes into contour silhouette
    for (let i = 1; i < activeBlips.length; i++) {
      const p = activeBlips[i - 1];
      const c = activeBlips[i];
      if (Math.abs(c.angle - p.angle) <= 4 && Math.abs(c.distance - p.distance) <= state.maxRange * 0.18) {
        const lineAlpha = Math.min(p.alpha, c.alpha) * 0.72;
        ctx.beginPath();
        ctx.moveTo(p.x, p.y);
        ctx.lineTo(c.x, c.y);
        ctx.strokeStyle = c.isDanger || p.isDanger
          ? `rgba(255, 77, 90, ${lineAlpha.toFixed(3)})`
          : `rgba(${theme.sweepRgb}, ${lineAlpha.toFixed(3)})`;
        ctx.lineWidth = 2.4;
        ctx.stroke();
      }
    }

    // Render glowing blip markers
    for (const b of activeBlips) {
      const rgb = b.isDanger ? "255, 77, 90" : theme.sweepRgb;
      ctx.beginPath();
      ctx.arc(b.x, b.y, 9, 0, Math.PI * 2);
      ctx.fillStyle = `rgba(${rgb}, ${(b.alpha * 0.25).toFixed(3)})`;
      ctx.fill();

      ctx.beginPath();
      ctx.arc(b.x, b.y, 3.6, 0, Math.PI * 2);
      ctx.fillStyle = `rgba(${rgb}, ${b.alpha.toFixed(3)})`;
      ctx.fill();
    }

    // Leading Sweep Beam
    const beamRad = degToCanvasRad(state.currentAngle);
    const bx = cx + Math.cos(beamRad) * radius;
    const by = cy + Math.sin(beamRad) * radius;

    ctx.save();
    ctx.shadowColor = theme.bright;
    ctx.shadowBlur = 12;
    ctx.beginPath();
    ctx.moveTo(cx, cy);
    ctx.lineTo(bx, by);
    ctx.strokeStyle = theme.bright;
    ctx.lineWidth = 2.2;
    ctx.stroke();
    ctx.restore();

    // Live Echo Target Reticle on current beam
    if (state.currentDistance > 0 && state.currentDistance <= state.maxRange) {
      const hitR = (state.currentDistance / state.maxRange) * radius;
      const hx = cx + Math.cos(beamRad) * hitR;
      const hy = cy + Math.sin(beamRad) * hitR;
      const isDanger = state.currentDistance <= state.alertRange;
      ctx.beginPath();
      ctx.arc(hx, hy, 8, 0, Math.PI * 2);
      ctx.strokeStyle = isDanger ? "#ff4d5a" : theme.bright;
      ctx.lineWidth = 1.6;
      ctx.stroke();
    }

    // Sensor Origin Hub
    ctx.beginPath();
    ctx.arc(cx, cy, 5.5, 0, Math.PI * 2);
    ctx.fillStyle = theme.bright;
    ctx.fill();
  }

  // Built-in Radar Simulation Engine
  function stepSimulation(now) {
    if (!state.simulating || state.paused) {
      state.simLastFrame = now;
      return;
    }

    const dt = state.simLastFrame ? Math.min(0.08, (now - state.simLastFrame) / 1000) : 0.016;
    state.simLastFrame = now;

    const degPerSec = state.speed === "FAST" ? 95 : state.speed === "SLOW" ? 28 : 52;
    let nextAngle = state.currentAngle + state.sweepDir * degPerSec * dt;

    if (nextAngle >= state.maxAngle) {
      nextAngle = state.maxAngle;
      state.sweepDir = -1;
    } else if (nextAngle <= state.minAngle) {
      nextAngle = state.minAngle;
      state.sweepDir = 1;
    }

    // Virtual targets scaled to maxRange
    const t = now / 1000;
    const targets = [
      { angle: 44, span: 7, dist: state.maxRange * 0.56 },
      { angle: 112 + Math.sin(t * 0.7) * 22, span: 6, dist: state.maxRange * 0.34 + Math.cos(t * 0.9) * (state.maxRange * 0.08) },
      { angle: 148, span: 9, dist: state.maxRange * 0.78 },
    ];

    let simDist = -1;
    for (const tgt of targets) {
      if (Math.abs(nextAngle - tgt.angle) <= tgt.span) {
        const noise = (Math.random() - 0.5) * 0.6;
        simDist = Math.max(2.5, tgt.dist + noise);
        break;
      }
    }

    ingestReading(nextAngle, simDist);
  }

  function animationLoop(now) {
    stepSimulation(now);
    drawRadar(now);
    requestAnimationFrame(animationLoop);
  }

  // Serial API Calls
  async function refreshPorts() {
    if (!hasApi()) {
      selectPort.innerHTML = `<option value="">Desktop API unavailable</option>`;
      return;
    }
    try {
      const ports = await window.pywebview.api.list_ports();
      const prev = selectPort.value;
      selectPort.innerHTML = "";
      if (!ports || ports.length === 0) {
        selectPort.innerHTML = `<option value="">No USB/COM ports found</option>`;
        return;
      }
      for (const p of ports) {
        const opt = document.createElement("option");
        opt.value = p.device;
        opt.textContent = p.label;
        if (p.device === prev || (!prev && p.is_arduino)) {
          opt.selected = true;
        }
        selectPort.appendChild(opt);
      }
    } catch (err) {
      showToast("Failed to scan COM ports");
    }
  }

  async function toggleConnection() {
    if (!hasApi()) {
      showToast("Launch via Radar GUI desktop app for Serial access");
      return;
    }
    if (state.connected) {
      await window.pywebview.api.disconnect();
      return;
    }
    const port = selectPort.value;
    if (!port) {
      showToast("Select a COM port first");
      return;
    }
    const baud = parseInt(selectBaud.value, 10) || 9600;
    serialNote.textContent = `Connecting to ${port} @ ${baud}...`;
    const res = await window.pywebview.api.connect(port, baud);
    if (!res.ok) {
      serialNote.textContent = res.error || "Connection failed";
      showToast(res.error || "Could not open serial port");
    }
  }

  async function sendSerialCmd(cmd) {
    if (state.connected && hasApi()) {
      await window.pywebview.api.send_command(cmd);
    }
  }

  // Event Listeners
  btnRefreshPorts.addEventListener("click", refreshPorts);
  btnConnect.addEventListener("click", toggleConnection);

  btnSimulate.addEventListener("click", async () => {
    if (state.connected && hasApi()) {
      await window.pywebview.api.disconnect();
    }
    state.simulating = !state.simulating;
    state.paused = false;
    state.manualAim = false;
    btnPause.textContent = "⏸ Pause";
    btnSimulate.classList.toggle("active", state.simulating);
    state.simLastFrame = performance.now();
    updateStatusBadge();
    updateTelemetryUI();
    showToast(state.simulating ? "Simulation active" : "Simulation stopped");
  });

  btnAudio.addEventListener("click", () => {
    state.audioEnabled = !state.audioEnabled;
    audioIcon.textContent = state.audioEnabled ? "🔊" : "🔇";
    audioLabel.textContent = state.audioEnabled ? "Sound: ON" : "Sound: OFF";
  });

  btnPause.addEventListener("click", () => {
    state.paused = !state.paused;
    if (!state.paused) state.manualAim = false;
    btnPause.textContent = state.paused ? "▶ Resume" : "⏸ Pause";
    sendSerialCmd(state.paused ? "PAUSE" : "RESUME");
    updateTelemetryUI();
  });

  speedGroup.addEventListener("click", (e) => {
    const btn = e.target.closest("[data-speed]");
    if (!btn) return;
    speedGroup.querySelectorAll(".seg-btn").forEach((b) => b.classList.remove("active"));
    btn.classList.add("active");
    state.speed = btn.dataset.speed;
    sendSerialCmd(`SPEED:${state.speed}`);
  });

  arcGroup.addEventListener("click", (e) => {
    const btn = e.target.closest("[data-arc]");
    if (!btn) return;
    arcGroup.querySelectorAll(".seg-btn").forEach((b) => b.classList.remove("active"));
    btn.classList.add("active");
    const [lo, hi] = btn.dataset.arc.split(",").map(Number);
    state.minAngle = lo;
    state.maxAngle = hi;
    sendSerialCmd(`RANGE:${lo},${hi}`);
  });

  manualAngleSlider.addEventListener("input", () => {
    const deg = parseInt(manualAngleSlider.value, 10);
    manualAngleLabel.textContent = `${deg}°`;
    state.manualAim = true;
    state.paused = true;
    btnPause.textContent = "▶ Resume";
    state.currentAngle = deg;
    sendSerialCmd(`ANGLE:${deg}`);
    updateTelemetryUI();
  });

  btnAutoSweep.addEventListener("click", () => {
    state.manualAim = false;
    state.paused = false;
    btnPause.textContent = "⏸ Pause";
    sendSerialCmd("RESUME");
    updateTelemetryUI();
  });

  selectMaxRange.addEventListener("change", () => {
    state.maxRange = parseInt(selectMaxRange.value, 10);
    alertRangeSlider.max = String(state.maxRange);
    if (state.alertRange > state.maxRange) {
      state.alertRange = Math.round(state.maxRange * 0.5);
      alertRangeSlider.value = String(state.alertRange);
      alertRangeLabel.textContent = `${state.alertRange} cm`;
    }
  });

  alertRangeSlider.addEventListener("input", () => {
    state.alertRange = parseInt(alertRangeSlider.value, 10);
    alertRangeLabel.textContent = `${state.alertRange} cm`;
  });

  chkFlip.addEventListener("change", () => {
    state.flipHorizontal = chkFlip.checked;
  });

  themeGroup.addEventListener("click", (e) => {
    const btn = e.target.closest("[data-theme]");
    if (!btn) return;
    themeGroup.querySelectorAll(".seg-btn").forEach((b) => b.classList.remove("active"));
    btn.classList.add("active");
    state.theme = btn.dataset.theme;
    document.body.setAttribute("data-theme", state.theme);
  });

  btnClearBlips.addEventListener("click", () => {
    state.blips.clear();
    state.trail = [];
    updateTelemetryUI();
  });

  btnClearLog.addEventListener("click", () => {
    logList.innerHTML = `<div class="log-empty">No proximity events logged yet.</div>`;
  });

  btnSnapshot.addEventListener("click", async () => {
    const dataUrl = canvas.toDataURL("image/png");
    if (hasApi()) {
      const res = await window.pywebview.api.save_snapshot(dataUrl);
      if (res && res.ok) {
        showToast(`Saved snapshot: ${res.filename}`);
        return;
      }
    }
    const a = document.createElement("a");
    a.href = dataUrl;
    a.download = `radar-snapshot-${Date.now()}.png`;
    a.click();
  });

  // Canvas Cursor Hover & Click-to-Aim
  canvas.addEventListener("mousemove", (e) => {
    const rect = canvas.getBoundingClientRect();
    const mx = e.clientX - rect.left;
    const my = e.clientY - rect.top;
    const { cx, cy, radius } = getRadarGeometry();
    const dx = mx - cx;
    const dy = cy - my;
    const distPx = Math.hypot(dx, dy);

    if (dy < 0 || distPx > radius) {
      elCursorReadout.textContent = "CURSOR: --° / -- cm";
      return;
    }

    let deg = (Math.atan2(dy, dx) * 180) / Math.PI;
    if (state.flipHorizontal) deg = 180 - deg;
    const distCm = (distPx / radius) * state.maxRange;
    elCursorReadout.textContent = `CURSOR: ${Math.round(deg)}° / ${distCm.toFixed(1)} cm`;
  });

  canvas.addEventListener("click", (e) => {
    const rect = canvas.getBoundingClientRect();
    const mx = e.clientX - rect.left;
    const my = e.clientY - rect.top;
    const { cx, cy, radius } = getRadarGeometry();
    const dx = mx - cx;
    const dy = cy - my;
    if (dy < 0 || Math.hypot(dx, dy) > radius) return;

    let deg = Math.round((Math.atan2(dy, dx) * 180) / Math.PI);
    if (state.flipHorizontal) deg = 180 - deg;
    deg = Math.max(0, Math.min(180, deg));

    manualAngleSlider.value = String(deg);
    manualAngleLabel.textContent = `${deg}°`;
    state.manualAim = true;
    state.paused = true;
    btnPause.textContent = "▶ Resume";
    state.currentAngle = deg;
    sendSerialCmd(`ANGLE:${deg}`);
    updateTelemetryUI();
    showToast(`Aimed servo to ${deg}°`);
  });

  // Wiring Modal
  btnWiring.addEventListener("click", () => wiringModal.classList.remove("hidden"));
  btnCloseWiring.addEventListener("click", () => wiringModal.classList.add("hidden"));
  wiringBackdrop.addEventListener("click", () => wiringModal.classList.add("hidden"));

  btnOpenSketch.addEventListener("click", async () => {
    if (hasApi()) {
      await window.pywebview.api.open_sketch();
    }
  });

  btnOpenFolder.addEventListener("click", async () => {
    if (hasApi()) {
      await window.pywebview.api.open_folder();
    }
  });

  window.addEventListener("resize", resizeCanvas);
  window.addEventListener("pywebviewready", () => {
    refreshPorts();
  });

  // Boot
  resizeCanvas();
  updateStatusBadge();
  updateTelemetryUI();
  requestAnimationFrame(animationLoop);
})();
