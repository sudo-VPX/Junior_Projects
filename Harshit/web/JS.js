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
