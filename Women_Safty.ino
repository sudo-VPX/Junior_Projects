// http://192.168.4.1
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

const char* ap_ssid     = "ESP8266";
const char* ap_password = "Protect_Her";

#ifndef D5
#define D5 14
#endif
#ifndef D6
#define D6 12
#endif
#ifndef D7
#define D7 13
#endif

const int BUTTON_PIN = D5;
const int GREEN_LED  = D6;
const int RED_LED    = D7;

bool alertActive = false;

ESP8266WebServer server(80);

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Women Safety</title>
  <style>
    * {
      box-sizing: border-box;
      margin: 0;
      padding: 0;
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
    }
    body {
      min-height: 100vh;
      display: flex;
      align-items: center;
      justify-content: center;
      padding: 20px;
      transition: background-color 0.5s, color 0.5s;
    }
    body.safe {
      background: linear-gradient(135deg, #e8f5e9, #c8e6c9);
      color: #1b5e20;
    }
    body.danger {
      background: linear-gradient(135deg, #4a0000, #8b0000);
      color: #ffffff;
      animation: flashBg 0.8s infinite alternate;
    }
    @keyframes flashBg {
      from { background: linear-gradient(135deg, #4a0000, #8b0000); }
      to { background: linear-gradient(135deg, #8b0000, #d32f2f); }
    }
    @keyframes pulse {
      0% { transform: scale(1); }
      100% { transform: scale(1.05); }
    }
    @keyframes shake {
      0%, 100% { transform: translateX(0); }
      25% { transform: translateX(-8px); }
      75% { transform: translateX(8px); }
    }
    .card {
      width: 100%;
      max-width: 440px;
      border-radius: 24px;
      padding: 40px 30px;
      text-align: center;
      transition: all 0.4s;
    }
    body.safe .card {
      background: #ffffff;
      border: 2px solid #66bb6a;
      box-shadow: 0 12px 40px rgba(76, 175, 80, 0.2);
    }
    body.danger .card {
      background: rgba(183, 28, 28, 0.9);
      border: 3px solid #ff5252;
      box-shadow: 0 0 50px rgba(255, 82, 82, 0.6);
      animation: pulse 0.6s infinite alternate;
    }
    .icon {
      font-size: 80px;
      margin-bottom: 16px;
    }
    .title {
      font-size: 28px;
      font-weight: 800;
      margin-bottom: 16px;
    }
    .message {
      font-size: 18px;
      line-height: 1.6;
      margin-bottom: 24px;
      font-weight: 500;
    }
    body.danger .message {
      animation: shake 0.5s infinite;
    }
    .badge {
      display: inline-block;
      padding: 10px 24px;
      border-radius: 50px;
      font-size: 14px;
      font-weight: 700;
      text-transform: uppercase;
      letter-spacing: 1.5px;
    }
    body.safe .badge {
      background: #e8f5e9;
      color: #2e7d32;
      border: 1px solid #a5d6a7;
    }
    body.danger .badge {
      background: #ff1744;
      color: #ffffff;
      animation: pulse 0.4s infinite alternate;
    }
    .leds {
      display: flex;
      justify-content: center;
      gap: 40px;
      margin-top: 28px;
    }
    .led-item {
      display: flex;
      flex-direction: column;
      align-items: center;
      gap: 8px;
      font-size: 13px;
      font-weight: 600;
    }
    .led-circle {
      width: 28px;
      height: 28px;
      border-radius: 50%;
      border: 2px solid rgba(0,0,0,0.15);
      transition: all 0.3s;
    }
    .led-green-on {
      background: #4caf50;
      box-shadow: 0 0 16px #4caf50, 0 0 30px rgba(76,175,80,0.4);
    }
    .led-green-off {
      background: #1b5e20;
      opacity: 0.25;
    }
    .led-red-on {
      background: #f44336;
      box-shadow: 0 0 16px #f44336, 0 0 30px rgba(244,67,54,0.5);
      animation: pulse 0.4s infinite alternate;
    }
    .led-red-off {
      background: #b71c1c;
      opacity: 0.25;
    }
    .hint {
      margin-top: 20px;
      font-size: 12px;
      opacity: 0.6;
    }
  </style>
</head>
<body class="safe" onclick="unlockAudio()">

  <div class="card">
    <div class="icon" id="icon">🛡️</div>
    <div class="title" id="title">Women Is Safe</div>
    <div class="message" id="message">Everything is normal. No alerts detected.</div>
    <div class="badge" id="badge">✅ SAFE</div>
    <div class="leds">
      <div class="led-item">
        <div class="led-circle led-green-on" id="greenLed"></div>
        <span>Green (D6)</span>
      </div>
      <div class="led-item">
        <div class="led-circle led-red-off" id="redLed"></div>
        <span>Red (D7)</span>
      </div>
    </div>
    <div class="hint" id="hint">Tap screen to enable alarm sound</div>
  </div>

  <script>
    var danger = false;
    var ctx = null;
    var sirenId = null;

    function unlockAudio() {
      if (!ctx) {
        ctx = new (window.AudioContext || window.webkitAudioContext)();
        document.getElementById('hint').innerText = 'Sound enabled';
      }
    }

    function beep(freq, dur) {
      if (!ctx) return;
      if (ctx.state === 'suspended') ctx.resume();
      var o = ctx.createOscillator();
      var g = ctx.createGain();
      o.connect(g);
      g.connect(ctx.destination);
      o.type = 'sawtooth';
      o.frequency.value = freq;
      g.gain.setValueAtTime(0.35, ctx.currentTime);
      g.gain.exponentialRampToValueAtTime(0.01, ctx.currentTime + dur);
      o.start();
      o.stop(ctx.currentTime + dur);
    }

    function startSiren() {
      if (sirenId) return;
      var hi = true;
      sirenId = setInterval(function() {
        beep(hi ? 880 : 587, 0.25);
        hi = !hi;
      }, 300);
    }

    function stopSiren() {
      if (sirenId) {
        clearInterval(sirenId);
        sirenId = null;
      }
    }

    function poll() {
      fetch('/status').then(function(r) { return r.json(); }).then(function(d) {
        var gl = document.getElementById('greenLed');
        var rl = document.getElementById('redLed');

        if (d.alert) {
          if (!danger) {
            danger = true;
            document.body.className = 'danger';
            document.getElementById('icon').innerText = '🚨';
            document.getElementById('title').innerText = 'EMERGENCY ALERT';
            document.getElementById('message').innerText = 'Tavisha Not Feeling Safe She Needs Help';
            document.getElementById('badge').innerText = '⚠️ DANGER';
            startSiren();
            if (navigator.vibrate) navigator.vibrate([400, 200, 400, 200, 400]);
          }
          gl.className = 'led-circle led-green-off';
          rl.className = 'led-circle led-red-on';
        } else {
          if (danger) {
            danger = false;
            document.body.className = 'safe';
            document.getElementById('icon').innerText = '🛡️';
            document.getElementById('title').innerText = 'Women Is Safe';
            document.getElementById('message').innerText = 'Everything is normal. No alerts detected.';
            document.getElementById('badge').innerText = '✅ SAFE';
            stopSiren();
          }
          gl.className = 'led-circle led-green-on';
          rl.className = 'led-circle led-red-off';
        }
      }).catch(function() {});
    }

    setInterval(poll, 400);
    poll();
  </script>
</body>
</html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html", INDEX_HTML);
}

void handleStatus() {
  String json = "{";
  json += "\"alert\":" + String(alertActive ? "true" : "false");
  json += "}";
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);

  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(RED_LED, LOW);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(ap_ssid, ap_password);

  Serial.println();
  Serial.println("Visit http://" + WiFi.softAPIP().toString());

  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.begin();
}

void loop() {
  server.handleClient();

  if (digitalRead(BUTTON_PIN) == LOW) {
    alertActive = true;
    digitalWrite(GREEN_LED, LOW);
    digitalWrite(RED_LED, HIGH);
  } else {
    alertActive = false;
    digitalWrite(GREEN_LED, HIGH);
    digitalWrite(RED_LED, LOW);
  }
}
