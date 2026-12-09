const els = {
  statusBadge: document.getElementById("statusBadge"),
  portSelect: document.getElementById("portSelect"),
  refreshPortsBtn: document.getElementById("refreshPortsBtn"),
  connectBtn: document.getElementById("connectBtn"),
  demoBtn: document.getElementById("demoBtn"),
  alertBanner: document.getElementById("alertBanner"),

  moistureStatusPill: document.getElementById("moistureStatusPill"),
  gaugeProgress: document.getElementById("gaugeProgress"),
  moistureValue: document.getElementById("moistureValue"),
  moistureRaw: document.getElementById("moistureRaw"),
  thresholdEcho: document.getElementById("thresholdEcho"),
  uptimeValue: document.getElementById("uptimeValue"),

  dhtStatusPill: document.getElementById("dhtStatusPill"),
  tempValue: document.getElementById("tempValue"),
  tempFahrenheit: document.getElementById("tempFahrenheit"),
  humidityValue: document.getElementById("humidityValue"),
  humidityHint: document.getElementById("humidityHint"),

  pumpStatePill: document.getElementById("pumpStatePill"),
  pumpIndicator: document.getElementById("pumpIndicator"),
  pumpHeadline: document.getElementById("pumpHeadline"),
  pumpSubtext: document.getElementById("pumpSubtext"),
  modeAutoBtn: document.getElementById("modeAutoBtn"),
  modeManualBtn: document.getElementById("modeManualBtn"),
  pumpOnBtn: document.getElementById("pumpOnBtn"),
  pumpOffBtn: document.getElementById("pumpOffBtn"),

  thresholdSlider: document.getElementById("thresholdSlider"),
  sliderValueLabel: document.getElementById("sliderValueLabel"),
  applyThresholdBtn: document.getElementById("applyThresholdBtn"),
  dryRawInput: document.getElementById("dryRawInput"),
  wetRawInput: document.getElementById("wetRawInput"),
  captureDryBtn: document.getElementById("captureDryBtn"),
  captureWetBtn: document.getElementById("captureWetBtn"),
  saveCalBtn: document.getElementById("saveCalBtn"),

  chartCanvas: document.getElementById("telemetryChart"),
  eventLog: document.getElementById("eventLog"),
};

const CIRCUMFERENCE = 2 * Math.PI * 72;
let latestState = null;
let sliderEditing = false;
let calEditing = false;

async function apiPost(url, payload = {}) {
  const res = await fetch(url, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(payload),
  });
  const data = await res.json().catch(() => ({}));
  if (!res.ok && data.message) {
    showAlert(data.message);
  }
  return { ok: res.ok, data };
}

function showAlert(msg) {
  if (!msg) {
    els.alertBanner.classList.add("hidden");
    els.alertBanner.textContent = "";
    return;
  }
  els.alertBanner.textContent = msg;
  els.alertBanner.classList.remove("hidden");
}

function formatUptime(sec) {
  const s = Number(sec || 0);
  if (s < 60) return `${s}s`;
  const m = Math.floor(s / 60);
  const rem = s % 60;
  if (m < 60) return `${m}m ${rem}s`;
  const h = Math.floor(m / 60);
  return `${h}h ${m % 60}m`;
}

function updatePortList(ports, activePort) {
  const current = els.portSelect.value;
  els.portSelect.innerHTML = `<option value="auto">Auto-detect COM</option>`;
  for (const p of ports || []) {
    const opt = document.createElement("option");
    opt.value = p.device;
    opt.textContent = `${p.device} — ${p.description}`;
    els.portSelect.appendChild(opt);
  }
  if (activePort && [...els.portSelect.options].some((o) => o.value === activePort)) {
    els.portSelect.value = activePort;
  } else if ([...els.portSelect.options].some((o) => o.value === current)) {
    els.portSelect.value = current;
  }
}

function renderGauge(moisture, threshold, raw) {
  const pct = Math.max(0, Math.min(100, Number(moisture || 0)));
  const offset = CIRCUMFERENCE * (1 - pct / 100);
  els.gaugeProgress.style.strokeDashoffset = offset.toFixed(2);

  let color = "#34d399";
  let statusText = "Optimal";
  let pillClass = "pill";

  if (pct < threshold) {
    color = "#f87171";
    statusText = "Needs Water";
    pillClass = "pill danger";
  } else if (pct > 80) {
    color = "#38bdf8";
    statusText = "Saturated";
    pillClass = "pill";
  }

  els.gaugeProgress.style.stroke = color;
  els.moistureValue.textContent = `${pct}%`;
  els.moistureRaw.textContent = `Raw ADC: ${raw ?? "--"}`;
  els.moistureStatusPill.textContent = statusText;
  els.moistureStatusPill.className = pillClass;
}

function renderChart(history) {
  const canvas = els.chartCanvas;
  const rect = canvas.parentElement.getBoundingClientRect();
  const dpr = window.devicePixelRatio || 1;
  const width = Math.max(300, Math.floor(rect.width - 20));
  const height = Math.max(200, Math.floor(rect.height - 20));

  if (canvas.width !== width * dpr || canvas.height !== height * dpr) {
    canvas.width = width * dpr;
    canvas.height = height * dpr;
  }

  const ctx = canvas.getContext("2d");
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, width, height);

  const padL = 36;
  const padR = 14;
  const padT = 14;
  const padB = 26;
  const plotW = width - padL - padR;
  const plotH = height - padT - padB;

  // Grid lines (0..100 scale)
  ctx.strokeStyle = "#20332d";
  ctx.fillStyle = "#8aa399";
  ctx.font = "11px Segoe UI, sans-serif";
  ctx.lineWidth = 1;

  for (let v = 0; v <= 100; v += 25) {
    const y = padT + plotH - (v / 100) * plotH;
    ctx.beginPath();
    ctx.moveTo(padL, y);
    ctx.lineTo(padL + plotW, y);
    ctx.stroke();
    ctx.fillText(String(v), 6, y + 4);
  }

  if (!history || history.length < 2) {
    ctx.fillStyle = "#8aa399";
    ctx.font = "13px Segoe UI, sans-serif";
    ctx.fillText("Waiting for live sensor samples...", padL + 20, padT + plotH / 2);
    return;
  }

  const stepX = plotW / Math.max(1, history.length - 1);

  // Shade pump ON intervals
  ctx.fillStyle = "rgba(52, 211, 153, 0.12)";
  history.forEach((pt, idx) => {
    if (pt.pump) {
      const x = padL + idx * stepX;
      ctx.fillRect(x - stepX * 0.5, padT, Math.max(2, stepX), plotH);
    }
  });

  const drawSeries = (key, color, maxScale = 100) => {
    ctx.beginPath();
    ctx.strokeStyle = color;
    ctx.lineWidth = 2.2;
    history.forEach((pt, idx) => {
      const val = Math.max(0, Math.min(maxScale, Number(pt[key] || 0)));
      const x = padL + idx * stepX;
      const y = padT + plotH - (val / maxScale) * plotH;
      if (idx === 0) ctx.moveTo(x, y);
      else ctx.lineTo(x, y);
    });
    ctx.stroke();
  };

  drawSeries("moisture", "#34d399", 100);
  drawSeries("humidity", "#38bdf8", 100);
  drawSeries("temp", "#fbbf24", 100);

  // X axis first/last timestamp
  ctx.fillStyle = "#8aa399";
  ctx.font = "11px Consolas, monospace";
  ctx.fillText(history[0].time, padL, height - 6);
  const lastLabel = history[history.length - 1].time;
  ctx.fillText(lastLabel, padL + plotW - ctx.measureText(lastLabel).width, height - 6);
}

function renderEvents(events) {
  if (!events || events.length === 0) {
    els.eventLog.innerHTML = `<li class="event-item info">No events yet.</li>`;
    return;
  }
  els.eventLog.innerHTML = events
    .map(
      (ev) =>
        `<li class="event-item ${ev.level || "info"}"><span class="event-time">${ev.time}</span><span>${ev.message}</span></li>`
    )
    .join("");
}

function renderState(state) {
  latestState = state;
  const t = state.telemetry || {};

  // Connection badge
  if (state.demo) {
    els.statusBadge.textContent = "Demo Mode";
    els.statusBadge.className = "status-badge demo";
    els.connectBtn.textContent = "Connect";
    els.demoBtn.textContent = "Exit Demo";
    els.demoBtn.classList.add("active");
    showAlert("");
  } else if (state.connected) {
    els.statusBadge.textContent = `Connected (${state.port})`;
    els.statusBadge.className = "status-badge connected";
    els.connectBtn.textContent = "Disconnect";
    els.demoBtn.textContent = "Demo Mode";
    els.demoBtn.classList.remove("active");
    showAlert("");
  } else {
    els.statusBadge.textContent = "Disconnected";
    els.statusBadge.className = "status-badge disconnected";
    els.connectBtn.textContent = "Connect";
    els.demoBtn.textContent = "Demo Mode";
    els.demoBtn.classList.remove("active");
    if (state.error) {
      showAlert(`Serial status: ${state.error}`);
    } else if (!state.ports || state.ports.length === 0) {
      showAlert("No Arduino COM port detected. Check USB cable or click Demo Mode to test the UI.");
    } else {
      showAlert("");
    }
  }

  updatePortList(state.ports, state.port);

  // Soil gauge
  renderGauge(t.moisture, t.threshold ?? 35, t.moistureRaw);
  els.thresholdEcho.textContent = `${t.threshold ?? 35}%`;
  els.uptimeValue.textContent = formatUptime(t.uptime);

  // DHT11
  if (t.dhtOk) {
    els.dhtStatusPill.textContent = "DHT11 OK";
    els.dhtStatusPill.className = "pill";
    const tempC = Number(t.temp || 0);
    const tempF = tempC * 1.8 + 32;
    els.tempValue.textContent = tempC.toFixed(1);
    els.tempFahrenheit.textContent = `${tempF.toFixed(1)} °F`;
    els.humidityValue.textContent = Number(t.humidity || 0).toFixed(1);
  } else {
    els.dhtStatusPill.textContent = state.connected ? "Check DHT11 Pin D2" : "Waiting";
    els.dhtStatusPill.className = state.connected ? "pill warn" : "pill neutral";
    els.tempValue.textContent = "--.-";
    els.tempFahrenheit.textContent = "--.- °F";
    els.humidityValue.textContent = "--.-";
  }

  // Pump & mode
  const isPumpOn = Boolean(t.pump);
  const isAuto = (t.mode || "auto") === "auto";
  els.pumpStatePill.textContent = isPumpOn ? "RUNNING" : "OFF";
  els.pumpStatePill.className = isPumpOn ? "pill" : "pill neutral";
  els.pumpIndicator.className = `pump-orb ${isPumpOn ? "on" : "off"}`;
  els.pumpHeadline.textContent = isPumpOn ? "Watering Active" : "Pump Idle";
  els.pumpSubtext.textContent = isAuto
    ? `Automatic control (triggers below ${t.threshold ?? 35}%)`
    : "Manual override active";

  els.modeAutoBtn.classList.toggle("active", isAuto);
  els.modeManualBtn.classList.toggle("active", !isAuto);

  // Settings sync unless user is dragging/typing
  if (!sliderEditing && typeof t.threshold === "number") {
    els.thresholdSlider.value = t.threshold;
    els.sliderValueLabel.textContent = `${t.threshold}%`;
  }
  if (!calEditing) {
    if (typeof t.dryRaw === "number") els.dryRawInput.value = t.dryRaw;
    if (typeof t.wetRaw === "number") els.wetRawInput.value = t.wetRaw;
  }

  renderChart(state.history || []);
  renderEvents(state.events || []);
}

async function pollState() {
  try {
    const res = await fetch("/api/state", { cache: "no-store" });
    if (res.ok) {
      const state = await res.json();
      renderState(state);
    }
  } catch (err) {
    showAlert("Lost connection to local Python web server.");
  }
}

// Event Listeners
els.connectBtn.addEventListener("click", async () => {
  if (latestState?.connected) {
    await apiPost("/api/disconnect");
  } else {
    await apiPost("/api/connect", { port: els.portSelect.value });
  }
  pollState();
});

els.refreshPortsBtn.addEventListener("click", pollState);

els.demoBtn.addEventListener("click", async () => {
  await apiPost("/api/demo", { enabled: !latestState?.demo });
  pollState();
});

els.modeAutoBtn.addEventListener("click", async () => {
  await apiPost("/api/command", { cmd: "MODE:AUTO" });
  pollState();
});

els.modeManualBtn.addEventListener("click", async () => {
  await apiPost("/api/command", { cmd: "MODE:MANUAL" });
  pollState();
});

els.pumpOnBtn.addEventListener("click", async () => {
  await apiPost("/api/command", { cmd: "PUMP:ON" });
  pollState();
});

els.pumpOffBtn.addEventListener("click", async () => {
  await apiPost("/api/command", { cmd: "PUMP:OFF" });
  pollState();
});

els.thresholdSlider.addEventListener("input", () => {
  sliderEditing = true;
  els.sliderValueLabel.textContent = `${els.thresholdSlider.value}%`;
});

els.thresholdSlider.addEventListener("change", () => {
  sliderEditing = false;
});

els.applyThresholdBtn.addEventListener("click", async () => {
  sliderEditing = false;
  await apiPost("/api/command", { cmd: `THRESH:${els.thresholdSlider.value}` });
  pollState();
});

[els.dryRawInput, els.wetRawInput].forEach((inp) => {
  inp.addEventListener("focus", () => (calEditing = true));
  inp.addEventListener("blur", () => (calEditing = false));
});

els.captureDryBtn.addEventListener("click", () => {
  if (latestState?.telemetry?.moistureRaw !== undefined) {
    els.dryRawInput.value = latestState.telemetry.moistureRaw;
  }
});

els.captureWetBtn.addEventListener("click", () => {
  if (latestState?.telemetry?.moistureRaw !== undefined) {
    els.wetRawInput.value = latestState.telemetry.moistureRaw;
  }
});

els.saveCalBtn.addEventListener("click", async () => {
  calEditing = false;
  const dry = parseInt(els.dryRawInput.value, 10);
  const wet = parseInt(els.wetRawInput.value, 10);
  await apiPost("/api/command", { cmd: `CAL:${dry},${wet}` });
  pollState();
});

window.addEventListener("resize", () => {
  if (latestState) renderChart(latestState.history || []);
});

pollState();
setInterval(pollState, 1000);
