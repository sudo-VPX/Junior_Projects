#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

static const char AP_SSID[] = "Watchtower_Team3";
static const char AP_PASS[] = "12345678";
static const char CORRECT_PIN[] = "7777";

static const uint8_t PIN_SDA = D2;
static const uint8_t PIN_SCL = D1;
static const uint8_t PIN_TRIG = D5;
static const uint8_t PIN_ECHO = D6;
static const uint8_t PIN_DHT = D7;
static const uint8_t PIN_MQ2 = A0;
static const uint8_t PIN_BUZZER = D0;
static const uint8_t PIN_RED = D8;
static const uint8_t PIN_GRN = D4;

enum Mode { DISARMED, ARMED, WARNING, INTRUSION, FIRE };
static Mode mode = DISARMED;
static Mode beforeFire = DISARMED;

static DHT dht(PIN_DHT, DHT22);
static LiquidCrystal_I2C* lcd = nullptr;
static uint8_t lcdAddr = 0;
static ESP8266WebServer server(80);

static unsigned long bootMs = 0, warnMs = 0, fireClrMs = 0, beepMs = 0;
static unsigned long tSonar = 0, tDht = 0, tMq2 = 0, tLcd = 0, tLog = 0;
static float distCm = -1.0f, tempC = NAN, humPct = NAN;
static bool dhtOk = false, grnOn = true, redOn = false, buzOn = false;
static uint8_t sonarHits = 0, dhtFails = 0, wrongPins = 0;
static int mq2Raw = 0;
static String eventText = "Ready";
static String rxLine = "";
static char lcd1[17] = "Watchtower Team3";
static char lcd2[17] = "Starting...     ";

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Watchtower Team 3 - Live Smart Security Monitor</title>
<style>
*{box-sizing:border-box;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
body{margin:0;background:#0b1120;color:#e2e8f0;display:flex;justify-content:center;padding:14px}
.wrap{width:100%;max-width:520px}
.card{background:#162032;border:1px solid #293548;border-radius:14px;padding:15px;margin-bottom:12px;box-shadow:0 10px 28px rgba(0,0,0,.35)}
.top{display:flex;justify-content:space-between;align-items:flex-start;gap:10px;flex-wrap:wrap}
h1{font-size:18px;margin:0}
.sub{font-size:12px;color:#94a3b8;margin:2px 0 0}
.conn{display:flex;gap:6px;align-items:center;margin-top:10px;flex-wrap:wrap}
.conn input{flex:1;min-width:130px;background:#0b1120;border:1px solid #334155;color:#e2e8f0;border-radius:8px;padding:8px 10px;font-size:13px}
.pill{display:inline-flex;align-items:center;gap:6px;font-size:12px;font-weight:700;padding:5px 10px;border-radius:999px;background:#0b1120;border:1px solid #334155}
.dot{width:8px;height:8px;border-radius:50%;background:#64748b}
.dot.live{background:#22c55e;box-shadow:0 0 8px #22c55e}
.modes{display:flex;gap:6px;flex-wrap:wrap;margin:10px 0}
.m{padding:5px 10px;border-radius:999px;font-size:11px;font-weight:700;background:#0b1120;color:#64748b;border:1px solid #293548}
.m.on.DISARMED{background:#14532d;color:#86efac;border-color:#22c55e}
.m.on.ARMED{background:#1e3a8a;color:#93c5fd;border-color:#3b82f6}
.m.on.WARNING{background:#78350f;color:#fde047;border-color:#eab308}
.m.on.INTRUSION,.m.on.FIRE{background:#7f1d1d;color:#fca5a5;border-color:#ef4444;animation:pulse 1s infinite}
@keyframes pulse{50%{opacity:.55}}
.lcd{background:#16381c;border:2px solid #2e5e36;border-radius:8px;padding:8px 12px;font-family:Consolas,monospace;font-size:15px;letter-spacing:1.5px;color:#a7f3d0;margin:10px 0;line-height:1.45}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.stat{background:#0b1120;border:1px solid #293548;border-radius:10px;padding:10px}
.lbl{font-size:11px;color:#94a3b8;text-transform:uppercase}
.val{font-size:20px;font-weight:700;margin-top:3px}
.bar{height:5px;background:#1e293b;border-radius:4px;margin-top:6px;overflow:hidden}
.fill{height:100%;width:0;background:#38bdf8;transition:width .25s}
.io{display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;margin-top:10px;padding:9px 11px;background:#0b1120;border-radius:10px;border:1px solid #293548;font-size:12px}
.ind{display:inline-flex;align-items:center;gap:5px}
.led{width:10px;height:10px;border-radius:50%;background:#334155}
.led.g{background:#22c55e;box-shadow:0 0 8px #22c55e}
.led.r{background:#ef4444;box-shadow:0 0 8px #ef4444}
.led.b{background:#f59e0b;box-shadow:0 0 8px #f59e0b}
.pinbox{background:#0b1120;border:1px solid #334155;border-radius:10px;padding:10px;text-align:center;font-size:24px;letter-spacing:8px;min-height:48px;margin-bottom:10px}
.pad{display:grid;grid-template-columns:repeat(4,1fr);gap:8px}
button{border:none;border-radius:9px;padding:11px 12px;font-size:15px;font-weight:700;background:#334155;color:#f8fafc;cursor:pointer}
button:active{transform:scale(.97)}
.ok{background:#16a34a}.clr{background:#dc2626}.fn{background:#2563eb}.sec{background:#475569;font-size:13px;padding:8px 11px}
.qrow{display:flex;gap:8px;margin-top:10px;flex-wrap:wrap}
.qrow button{flex:1;min-width:110px;font-size:13px;padding:9px 8px}
.msg{font-size:13px;color:#cbd5e1;margin-top:8px;text-align:center;min-height:18px}
.log{background:#0b1120;border:1px solid #293548;border-radius:8px;padding:8px 10px;font-size:11px;font-family:Consolas,monospace;color:#94a3b8;max-height:92px;overflow:auto;margin-top:8px}
.meta{font-size:11px;color:#94a3b8;line-height:1.5}
</style>
</head>
<body>
<div class="wrap">
  <div class="card">
    <div class="top">
      <div>
        <h1>Watchtower (Team No. 3)</h1>
        <p class="sub">Multi-Sensor Smart Security &amp; Safety Monitor</p>
      </div>
      <span class="pill"><span id="cDot" class="dot"></span><span id="cTxt">Disconnected</span></span>
    </div>
    <div class="conn">
      <input id="hostIn" placeholder="192.168.4.1 or localhost:8080">
      <button id="connBtn" class="fn" onclick="toggleConn()">Connect</button>
      <button class="sec" onclick="connectUsb()">USB Serial</button>
    </div>
    <div class="modes">
      <span id="mDISARMED" class="m">DISARMED</span>
      <span id="mARMED" class="m">ARMED</span>
      <span id="mWARNING" class="m">WARNING</span>
      <span id="mINTRUSION" class="m">INTRUSION</span>
      <span id="mFIRE" class="m">FIRE</span>
    </div>
    <div id="warnMsg" class="msg" style="margin:0 0 6px;color:#fde047;font-weight:700"></div>
    <div class="lcd">
      <div id="lcd1">Watchtower Team3</div>
      <div id="lcd2">Click Connect...</div>
    </div>
    <div class="grid">
      <div class="stat">
        <div class="lbl">Ultrasonic (&lt;50 cm)</div>
        <div id="dist" class="val">--</div>
        <div class="bar"><div id="distBar" class="fill"></div></div>
      </div>
      <div class="stat">
        <div class="lbl">MQ-2 Gas (&ge;450 Fire)</div>
        <div id="gas" class="val">--</div>
        <div class="bar"><div id="gasBar" class="fill" style="background:#f97316"></div></div>
      </div>
      <div class="stat">
        <div class="lbl">Temperature (DHT22)</div>
        <div id="temp" class="val">--</div>
      </div>
      <div class="stat">
        <div class="lbl">Humidity (DHT22)</div>
        <div id="hum" class="val">--</div>
      </div>
    </div>
    <div class="io">
      <span class="ind"><span id="gLed" class="led"></span>Green LED</span>
      <span class="ind"><span id="rLed" class="led"></span>Red LED</span>
      <span class="ind"><span id="buzLed" class="led"></span>Buzzer</span>
      <span id="lcdAddr" style="color:#94a3b8">LCD: --</span>
    </div>
  </div>

  <div class="card">
    <div class="lbl" style="margin-bottom:6px">Web &amp; Keyboard PIN Control (Default: 7777)</div>
    <div id="pinView" class="pinbox">----</div>
    <div class="pad">
      <button onclick="k('1')">1</button><button onclick="k('2')">2</button><button onclick="k('3')">3</button><button class="fn" onclick="k('C')">DEL</button>
      <button onclick="k('4')">4</button><button onclick="k('5')">5</button><button onclick="k('6')">6</button><button class="clr" onclick="k('*')">CLR</button>
      <button onclick="k('7')">7</button><button onclick="k('8')">8</button><button onclick="k('9')">9</button><button class="ok" style="grid-row:span 2" onclick="sub()">#</button>
      <button style="grid-column:span 3" onclick="k('0')">0</button>
    </div>
    <div class="qrow">
      <button class="ok" onclick="sendCode('7777')">Quick Arm / Disarm (7777)</button>
      <button class="sec" onclick="poll(true)">Refresh Now</button>
    </div>
    <div id="evt" class="msg">Ready</div>
    <div id="logBox" class="log"></div>
  </div>

  <div class="card meta">
    <b>Team IDs:</b> 2611981049, 2611981056, 2611981066, 2611981067, 2611981068<br>
    <b>SDGs:</b> SDG 3 (Good Health &amp; Well-being) &bull; SDG 9 (Industry, Innovation &amp; Infrastructure) &bull; SDG 11 (Sustainable Cities &amp; Communities)<br>
    <b>Keyboard:</b> Press <code>0-9</code> to type PIN, <code>Enter</code> to submit, <code>Backspace</code> to delete, <code>Esc</code> to clear.
  </div>
</div>

<script>
const defaultHost=(location.protocol==='http:'||location.protocol==='https:')?location.host:'localhost:8080';
document.getElementById('hostIn').value=defaultHost;
let pollingActive=false,live=false,timer=null,usbPort=null,usbReader=null,usbWriter=null,pin='',lastEvent='';

function baseUrl(){
  let h=document.getElementById('hostIn').value.trim();
  if(!h)return '';
  if(h.endsWith('/'))h=h.slice(0,-1);
  return h.startsWith('http')?h:'http:'+String.fromCharCode(47,47)+h;
}
function addLog(t){
  const b=document.getElementById('logBox');
  const tm=new Date().toLocaleTimeString();
  b.innerHTML=`<div>[${tm}] ${t}</div>`+b.innerHTML;
  while(b.children.length>20)b.removeChild(b.lastChild);
}
function setConnUI(isLive,label){
  live=isLive;
  document.getElementById('cDot').className='dot'+(isLive?' live':'');
  document.getElementById('cTxt').textContent=label||(isLive?'Live':'Disconnected');
  document.getElementById('connBtn').textContent=pollingActive?'Disconnect':'Connect';
  document.getElementById('connBtn').className=pollingActive?'clr':'fn';
}
function resetUIDisconnected(msg,lcdSub){
  ['DISARMED','ARMED','WARNING','INTRUSION','FIRE'].forEach(m=>{
    document.getElementById('m'+m).className='m '+m;
  });
  document.getElementById('dist').textContent='--';
  document.getElementById('distBar').style.width='0%';
  document.getElementById('gas').textContent='--';
  document.getElementById('gasBar').style.width='0%';
  document.getElementById('temp').textContent='--';
  document.getElementById('hum').textContent='--';
  document.getElementById('warnMsg').textContent='';
  document.getElementById('lcd1').textContent='Watchtower Team3';
  document.getElementById('lcd2').textContent=lcdSub||'Disconnected    ';
  document.getElementById('gLed').className='led';
  document.getElementById('rLed').className='led';
  document.getElementById('buzLed').className='led';
  document.getElementById('lcdAddr').textContent='LCD: --';
  document.getElementById('evt').textContent=msg||'Disconnected';
}
function toggleConn(){
  if(pollingActive){
    pollingActive=false;
    clearInterval(timer);timer=null;
    if(usbPort){try{usbPort.close();}catch(e){} usbPort=null;usbWriter=null;}
    setConnUI(false,'Disconnected');
    resetUIDisconnected('Disconnected','Click Connect...');
    addLog('Disconnected by user');
  }else{
    startHttp();
  }
}
function startHttp(){
  clearInterval(timer);
  pollingActive=true;
  setConnUI(false,'Connecting...');
  poll(true);
  timer=setInterval(()=>poll(false),500);
}
async function connectUsb(){
  if(!('serial' in navigator)){
    addLog('Web Serial requires Chrome or Edge');
    return;
  }
  try{
    clearInterval(timer);
    usbPort=await navigator.serial.requestPort();
    await usbPort.open({baudRate:115200});
    usbWriter=usbPort.writable.getWriter();
    pollingActive=true;
    setConnUI(true,'USB Live');
    addLog('USB Serial connected at 115200 baud');
    readUsbLoop();
    timer=setInterval(()=>writeUsb('JSON\n'),550);
  }catch(e){
    pollingActive=false;
    setConnUI(false,'USB Failed');
    addLog('USB error: '+e.message);
  }
}
async function writeUsb(txt){
  if(!usbWriter)return;
  try{await usbWriter.write(new TextEncoder().encode(txt));}catch(e){}
}
async function readUsbLoop(){
  const dec=new TextDecoderStream();
  usbPort.readable.pipeTo(dec.writable);
  usbReader=dec.readable.getReader();
  let buf='';
  try{
    while(true){
      const {value,done}=await usbReader.read();
      if(done)break;
      buf+=value;
      const lines=buf.split(/\r?\n/);
      buf=lines.pop();
      for(const ln of lines){
        const s=ln.trim();
        if(s.startsWith('{')&&s.endsWith('}')){
          try{applyData(JSON.parse(s));}catch(e){}
        }
      }
    }
  }catch(e){}
}

const render=()=>document.getElementById('pinView').textContent=pin?'*'.repeat(pin.length):'----';
function k(c){
  if(c==='*')pin='';
  else if(c==='C')pin=pin.slice(0,-1);
  else if(pin.length<8)pin+=c;
  render();
}
function sub(){
  if(!pin)return;
  const p=pin;pin='';render();
  sendCode(p);
}
async function sendCode(code){
  if(usbPort){
    await writeUsb(code+'#\n');
    addLog('Sent PIN over USB');
    return;
  }
  try{
    const r=await fetch(baseUrl()+'/api/pin?code='+encodeURIComponent(code),{method:'POST'});
    const d=await r.json();
    document.getElementById('evt').textContent=d.message||'Submitted';
    addLog('PIN -> '+(d.message||'OK'));
    poll(false);
  }catch(e){
    document.getElementById('evt').textContent='Connect first!';
    addLog('PIN failed: not connected');
  }
}
document.addEventListener('keydown',e=>{
  if(document.activeElement===document.getElementById('hostIn'))return;
  if(e.key>='0'&&e.key<='9')k(e.key);
  else if(e.key==='Enter'||e.key==='#'){e.preventDefault();sub();}
  else if(e.key==='Backspace'){e.preventDefault();k('C');}
  else if(e.key==='Escape'||e.key==='*')k('*');
});

function applyData(d){
  if(d.usb_ok===false){
    setConnUI(false,'USB Disconnected');
    resetUIDisconnected(d.event||'ESP8266 disconnected','Plug in ESP8266 ');
    if(d.event&&d.event!==lastEvent){lastEvent=d.event;addLog(d.event);}
    return;
  }
  setConnUI(true,usbPort?'USB Live':'Live');
  ['DISARMED','ARMED','WARNING','INTRUSION','FIRE'].forEach(m=>{
    document.getElementById('m'+m).className='m '+m+(d.mode===m?' on':'');
  });
  document.getElementById('dist').textContent=d.dist>=0?d.dist.toFixed(1)+' cm':'--';
  const dPct=d.dist>=0?Math.max(0,Math.min(100,100-(d.dist/2))):0;
  document.getElementById('distBar').style.width=dPct+'%';
  document.getElementById('gas').textContent=d.warmup>0?d.gas+' (W:'+d.warmup+'s)':d.gas;
  document.getElementById('gasBar').style.width=Math.min(100,(d.gas/10.23))+'%';
  document.getElementById('temp').textContent=d.dht?d.temp.toFixed(1)+' C':'--';
  document.getElementById('hum').textContent=d.dht?d.hum.toFixed(0)+' %':'--';
  document.getElementById('warnMsg').textContent=d.warn>0?'APPROACH DETECTED! Enter PIN in '+d.warn+'s':'';
  document.getElementById('lcd1').textContent=d.lcd1||d.mode;
  document.getElementById('lcd2').textContent=d.lcd2||'';
  document.getElementById('gLed').className='led'+(d.grn?' g':'');
  document.getElementById('rLed').className='led'+(d.red?' r':'');
  document.getElementById('buzLed').className='led'+(d.buz?' b':'');
  document.getElementById('lcdAddr').textContent='LCD: '+(d.lcd||'None');
  if(d.event){
    document.getElementById('evt').textContent=d.event;
    if(d.event!==lastEvent){lastEvent=d.event;addLog(d.event);}
  }
}
async function poll(manual){
  if(!pollingActive)return;
  try{
    const r=await fetch(baseUrl()+'/api/status',{cache:'no-store'});
    const d=await r.json();
    if(pollingActive)applyData(d);
  }catch(e){
    if(manual)addLog('Cannot reach '+baseUrl());
    setConnUI(false,'Offline');
    resetUIDisconnected('Server offline - check Wi-Fi or live_bridge.py','Offline         ');
  }
}
startHttp();
</script>
</body>
</html>
)rawliteral";

const char* modeName(Mode m) {
  static const char* names[] = {"DISARMED", "ARMED", "WARNING", "INTRUSION", "FIRE"};
  return names[m];
}

void setMode(Mode next, const char* reason) {
  if (mode == next) return;
  Mode prev = mode;
  mode = next;
  eventText = String(modeName(next)) + ": " + reason;
  if (next == WARNING) warnMs = millis();
  Serial.printf("[STATE] %s -> %s (%s)\n", modeName(prev), modeName(next), reason);
}

String checkPin(const String& p) {
  if (!p.length()) return "Empty PIN";
  if (p == CORRECT_PIN) {
    wrongPins = 0;
    beepMs = millis() + 120;
    if (mode == DISARMED) { setMode(ARMED, "PIN OK"); return "System Armed"; }
    if (mode == ARMED || mode == WARNING || mode == INTRUSION) { setMode(DISARMED, "PIN OK"); return "System Disarmed"; }
    beforeFire = DISARMED;
    eventText = "Disarmed; FIRE active until gas clears";
    return eventText;
  }
  wrongPins++;
  if (wrongPins >= 3) {
    wrongPins = 0;
    if (mode != FIRE) { setMode(INTRUSION, "3 wrong PINs"); return "3 wrong PINs - INTRUSION"; }
    return "3 wrong PINs (FIRE active)";
  }
  beepMs = millis() + 240;
  eventText = String("Wrong PIN (") + wrongPins + "/3)";
  return eventText;
}

float readSonar() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long us = pulseIn(PIN_ECHO, HIGH, 25000UL);
  return us ? (us * 0.0343f) / 2.0f : -1.0f;
}

void updateSensors(unsigned long now) {
  if (now - tMq2 >= 250UL) {
    tMq2 = now;
    mq2Raw = analogRead(PIN_MQ2);
    if (now - bootMs >= 20000UL) {
      if (mode != FIRE && mq2Raw >= 450) {
        beforeFire = (mode == ARMED || mode == WARNING || mode == INTRUSION) ? ARMED : DISARMED;
        fireClrMs = 0;
        setMode(FIRE, "MQ-2 gas/smoke high");
      } else if (mode == FIRE) {
        if (mq2Raw <= 380) {
          if (!fireClrMs) fireClrMs = now;
          else if (now - fireClrMs >= 2000UL) { fireClrMs = 0; setMode(beforeFire, "Gas cleared"); }
        } else fireClrMs = 0;
      }
    }
  }

  if (now - tSonar >= 120UL) {
    tSonar = now;
    distCm = readSonar();
    if (mode == ARMED && distCm > 0 && distCm <= 50.0f) {
      if (++sonarHits >= 2) { sonarHits = 0; setMode(WARNING, "Motion < 50 cm"); }
    } else sonarHits = 0;
  }

  if (now - tDht >= 2500UL) {
    tDht = now;
    float t = dht.readTemperature(), h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) { tempC = t; humPct = h; dhtOk = true; dhtFails = 0; }
    else if (++dhtFails >= 3) dhtOk = false;
  }

  unsigned long cur = millis();
  if (mode == WARNING && cur >= warnMs && (cur - warnMs >= 10000UL)) setMode(INTRUSION, "10s timeout");
}

void updateOutputs(unsigned long now) {
  bool grn = false, red = false, buz = (now < beepMs);
  if (mode == DISARMED) grn = true;
  else if (mode == ARMED) grn = (now % 1500UL) < 250UL;
  else if (mode == WARNING) { red = (now % 500UL) < 200UL; buz = buz || red; }
  else if (mode == INTRUSION) { red = (now % 250UL) < 180UL; buz = true; }
  else if (mode == FIRE) { unsigned long p = now % 800UL; red = (p < 150UL) || (p >= 250UL && p < 400UL); buz = red; }

  grnOn = grn; redOn = red; buzOn = buz;
  digitalWrite(PIN_GRN, grn ? LOW : HIGH);
  digitalWrite(PIN_RED, red ? HIGH : LOW);
  digitalWrite(PIN_BUZZER, buz ? HIGH : LOW);
}

void updateLcdText(unsigned long now) {
  unsigned long cur = millis(), el = cur - bootMs;
  if (mode == DISARMED && el < 20000UL) snprintf(lcd1, 17, "DISARMED  W:%2lus ", (20000UL - el + 999) / 1000);
  else if (mode == WARNING) {
    unsigned long rem = (cur >= warnMs && cur - warnMs < 10000UL) ? (10000UL - (cur - warnMs) + 999) / 1000 : 0;
    snprintf(lcd1, 17, "WARNING! %2lus PIN", rem);
  }
  else if (mode == FIRE) snprintf(lcd1, 17, "FIRE!  GAS:%4d ", mq2Raw);
  else if (mode == INTRUSION) snprintf(lcd1, 17, "INTRUSION ALERT!");
  else if (distCm >= 0) snprintf(lcd1, 17, "%-8s D:%3dcm", modeName(mode), (int)(distCm + 0.5f));
  else snprintf(lcd1, 17, "%-16s", modeName(mode));

  if (dhtOk) snprintf(lcd2, 17, "%4.1fC %2d%% G:%4d", tempC, (int)(humPct + 0.5f), mq2Raw);
  else snprintf(lcd2, 17, "--.-C --%% G:%4d", mq2Raw);

  if (lcd && now - tLcd >= 250UL) {
    tLcd = now;
    lcd->setCursor(0, 0); lcd->print(lcd1);
    lcd->setCursor(0, 1); lcd->print(lcd2);
  }
}

String buildStatusJson() {
  unsigned long now = millis(), el = now - bootMs;
  int wUp = el < 20000UL ? (int)((20000UL - el + 999) / 1000) : 0;
  int wrn = (mode == WARNING && now >= warnMs && now - warnMs < 10000UL) ? (int)((10000UL - (now - warnMs) + 999) / 1000) : 0;
  return "{\"mode\":\"" + String(modeName(mode)) + "\",\"dist\":" + String(distCm, 1) +
         ",\"gas\":" + String(mq2Raw) + ",\"warmup\":" + String(wUp) +
         ",\"warn\":" + String(wrn) + ",\"dht\":" + String(dhtOk ? "true" : "false") +
         ",\"temp\":" + String(dhtOk ? tempC : 0.0f, 1) + ",\"hum\":" + String(dhtOk ? humPct : 0.0f, 1) +
         ",\"lcd\":\"" + (lcdAddr ? ("0x" + String(lcdAddr, HEX)) : "None") +
         "\",\"lcd1\":\"" + String(lcd1) + "\",\"lcd2\":\"" + String(lcd2) +
         "\",\"grn\":" + String(grnOn ? "true" : "false") +
         ",\"red\":" + String(redOn ? "true" : "false") +
         ",\"buz\":" + String(buzOn ? "true" : "false") +
         ",\"event\":\"" + eventText + "\"}";
}

void setup() {
  Serial.begin(115200);
  bootMs = millis();
  pinMode(PIN_TRIG, OUTPUT); pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BUZZER, OUTPUT); pinMode(PIN_RED, OUTPUT); pinMode(PIN_GRN, OUTPUT);
  digitalWrite(PIN_GRN, LOW);
  dht.begin();
  Wire.begin(PIN_SDA, PIN_SCL);

  for (uint8_t a : {0x27, 0x3F}) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { lcdAddr = a; break; }
  }
  if (lcdAddr) {
    lcd = new LiquidCrystal_I2C(lcdAddr, 16, 2);
    lcd->init(); lcd->backlight();
    lcd->print("Watchtower Team3");
    lcd->setCursor(0, 1); lcd->print("192.168.4.1");
    delay(1200); lcd->clear();
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  server.enableCORS(true);
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/status", HTTP_GET, []() { server.send(200, "application/json", buildStatusJson()); });
  server.on("/api/pin", HTTP_POST, []() {
    String msg = checkPin(server.arg("code"));
    server.send(200, "application/json", "{\"message\":\"" + msg + "\"}");
  });
  server.begin();

  Serial.printf("\nWatchtower Team 3 | AP: %s | Pass: %s | IP: 192.168.4.1 | PIN: %s\n", AP_SSID, AP_PASS, CORRECT_PIN);
}

void loop() {
  unsigned long now = millis();
  server.handleClient();

  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      rxLine.trim();
      if (rxLine.equalsIgnoreCase("JSON")) Serial.println(buildStatusJson());
      else if (rxLine.equalsIgnoreCase("STATUS")) Serial.printf("Mode=%s Dist=%.1f Gas=%d\n", modeName(mode), distCm, mq2Raw);
      else if (rxLine.startsWith("PIN:")) Serial.println(checkPin(rxLine.substring(4)));
      else if (rxLine.endsWith("#")) Serial.println(checkPin(rxLine.substring(0, rxLine.length() - 1)));
      rxLine = "";
    } else if (rxLine.length() < 20) rxLine += c;
  }

  updateSensors(now);
  updateOutputs(now);
  updateLcdText(now);
  if (now - tLog >= 2000UL) {
    tLog = now;
    Serial.printf("[LOG] %s | D=%.1fcm | T=%.1fC H=%.0f%% | Gas=%d\n", modeName(mode), distCm, tempC, humPct, mq2Raw);
  }
  yield();
}
