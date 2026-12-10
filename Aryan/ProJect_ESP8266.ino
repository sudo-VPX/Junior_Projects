#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <EEPROM.h>

static const char AP_SSID[] = "Watchtower_Team3";
static const char AP_PASS[] = "12345678";
static const char CORRECT_PIN[] = "7777";

// Optional: set your router/hotspot credentials here (or configure via Web UI / Serial WIFI:SSID,PASS)
static const char DEFAULT_STA_SSID[] = "Vivo";
static const char DEFAULT_STA_PASS[] = "12344321";

static const char TS_CHANNEL_ID[] = "3606277";
static const char TS_WRITE_KEY[] = "HO9RBFCX6JPB678S";
static const char TS_CHANNEL_URL[] = "https://thingspeak.mathworks.com/channels/3606277/private_show";
static const unsigned long TS_MIN_MS = 15200UL;
static const unsigned long TS_AUTO_MS = 16000UL;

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
static Mode lastCloudMode = DISARMED;

static DHT dht(PIN_DHT, DHT22);
static LiquidCrystal_I2C* lcd = nullptr;
static uint8_t lcdAddr = 0;
static ESP8266WebServer server(80);

static unsigned long bootMs = 0, warnMs = 0, fireClrMs = 0, beepMs = 0;
static unsigned long tSonar = 0, tDht = 0, tMq2 = 0, tLcd = 0, tLog = 0;
static unsigned long lastCloudMs = 0;
static float distCm = -1.0f, tempC = NAN, humPct = NAN;
static bool dhtOk = false, grnOn = true, redOn = false, buzOn = false;
static bool cloudEnabled = true, cloudHasUploaded = false;
static uint8_t sonarHits = 0, dhtFails = 0, wrongPins = 0;
static int mq2Raw = 0;
static long lastEntryId = 0;
static unsigned long cloudCount = 0;
static String staSsid = "", staPass = "";
static String cloudStatus = "Wi-Fi AP only (use live_bridge.py or set Wi-Fi)";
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
.cloud-top{display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;margin-bottom:8px}
.cloud-link{color:#38bdf8;font-size:12px;font-weight:700;text-decoration:none}
.cloud-link:hover{text-decoration:underline}
.cgrid{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-bottom:8px}
.cstat{background:#0b1120;border:1px solid #293548;border-radius:8px;padding:8px 10px;font-size:12px}
.cstat b{display:block;font-size:14px;color:#f8fafc;margin-top:2px}
.wifi-row{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}
.wifi-row input{flex:1;min-width:110px;background:#0b1120;border:1px solid #334155;color:#e2e8f0;border-radius:8px;padding:7px 9px;font-size:12px}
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

  <div class="card">
    <div class="cloud-top">
      <div>
        <div class="lbl">ThingSpeak Cloud Sync (Channel 3606277)</div>
        <div id="cloudStat" class="sub">Waiting for sensor data...</div>
      </div>
      <a class="cloud-link" href="https://thingspeak.mathworks.com/channels/3606277/private_show" target="_blank" rel="noopener">Open Channel &#8599;</a>
    </div>
    <div class="cgrid">
      <div class="cstat"><span class="lbl">Last Entry ID</span><b id="cloudEntry">--</b></div>
      <div class="cstat"><span class="lbl">Uploads / Next</span><b id="cloudCount">0</b></div>
    </div>
    <div class="qrow" style="margin-top:0">
      <button id="cloudAutoBtn" class="ok" onclick="toggleCloud()">Auto Upload: ON</button>
      <button class="fn" onclick="uploadCloudNow()">Upload Now</button>
      <button class="sec" onclick="loadCloudHistory()">Refresh Feed</button>
    </div>
    <div id="cloudFeed" class="log">Click Refresh Feed to view recent ThingSpeak entries...</div>
    <details style="margin-top:8px">
      <summary class="sub" style="cursor:pointer">Direct ESP8266 Wi-Fi Uplink (Optional, no PC needed): <span id="staInfo">AP Only</span></summary>
      <div class="wifi-row">
        <input id="wifiSsid" placeholder="Router/Hotspot Wi-Fi SSID">
        <input id="wifiPass" type="password" placeholder="Wi-Fi Password">
        <button class="fn" onclick="saveWifi()">Connect</button>
        <button class="sec" onclick="clearWifi()">AP Only</button>
      </div>
    </details>
  </div>

  <div class="card meta">
    <b>Team IDs:</b> 2611981049, 2611981056, 2611981066, 2611981067, 2611981068<br>
    <b>SDGs:</b> SDG 3 (Good Health &amp; Well-being) &bull; SDG 9 (Industry, Innovation &amp; Infrastructure) &bull; SDG 11 (Sustainable Cities &amp; Communities)<br>
    <b>Cloud Fields:</b> F1=Gas(MQ-2), F2=Distance(cm), F3=Temp(C), F4=Humidity(%), F5=Mode(0-4).<br>
    <b>Keyboard:</b> Press <code>0-9</code> to type PIN, <code>Enter</code> to submit, <code>Backspace</code> to delete, <code>Esc</code> to clear.
  </div>
</div>

<script>
const TS_CHANNEL='3606277',TS_WRITE='HO9RBFCX6JPB678S',TS_READ='G4WDSAW2A7GS14WK';
const MODE_CODE={DISARMED:0,ARMED:1,WARNING:2,INTRUSION:3,FIRE:4};
const defaultHost=(location.protocol==='http:'||location.protocol==='https:')?location.host:'localhost:8080';
document.getElementById('hostIn').value=defaultHost;
let pollingActive=false,live=false,timer=null,usbPort=null,usbReader=null,usbWriter=null,pin='',lastEvent='';
let lastSnap=null,webCloudAuto=true,webLastUpload=0,webUploadCount=0,webLastEntry=null,webLastMode=null,webUploading=false;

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
  if(document.activeElement&&document.activeElement.tagName==='INPUT')return;
  if(e.key>='0'&&e.key<='9')k(e.key);
  else if(e.key==='Enter'||e.key==='#'){e.preventDefault();sub();}
  else if(e.key==='Backspace'){e.preventDefault();k('C');}
  else if(e.key==='Escape'||e.key==='*')k('*');
});

function renderCloudUI(c){
  if(!c)return;
  const autoOn=!!c.enabled;
  const btn=document.getElementById('cloudAutoBtn');
  btn.textContent='Auto Upload: '+(autoOn?'ON':'OFF');
  btn.className=autoOn?'ok':'sec';
  document.getElementById('cloudEntry').textContent=c.last_entry_id?('#'+c.last_entry_id):'--';
  const nextTxt=(autoOn&&c.next_upload_in>0)?(' (next '+c.next_upload_in+'s)'):'';
  document.getElementById('cloudCount').textContent=(c.upload_count||0)+nextTxt;
  document.getElementById('cloudStat').textContent=c.status_text||'Ready';
}

async function uploadDirectToThingSpeak(snap,force){
  if(!snap||webUploading)return;
  const now=Date.now();
  const elapsed=(now-webLastUpload)/1000;
  if(webLastUpload>0&&elapsed<15.2){
    if(force)document.getElementById('cloudStat').textContent='ThingSpeak 15s limit: wait '+Math.ceil(15.2-elapsed)+'s';
    return;
  }
  webUploading=true;
  document.getElementById('cloudStat').textContent='Uploading to ThingSpeak...';
  try{
    const p=new URLSearchParams();
    p.set('api_key',TS_WRITE);
    p.set('field1',snap.dist>=0?snap.dist.toFixed(1):'-1');
    p.set('field2',String(snap.gas||0));
    if(snap.dht){
      p.set('field3',Number(snap.temp).toFixed(1));
      p.set('field4',Number(snap.hum).toFixed(1));
    }
    p.set('field5',String(MODE_CODE[snap.mode]??0));
    p.set('status',`${snap.mode} | D=${snap.dist>=0?snap.dist.toFixed(1)+'cm':'--'} | Gas=${snap.gas}`);
    const r=await fetch('https://api.thingspeak.com/update',{method:'POST',body:p});
    const txt=(await r.text()).trim();
    const id=parseInt(txt,10);
    if(id>0){
      webLastUpload=Date.now();
      webLastEntry=id;
      webUploadCount++;
      webLastMode=snap.mode;
      renderCloudUI({enabled:webCloudAuto,last_entry_id:webLastEntry,upload_count:webUploadCount,next_upload_in:webCloudAuto?16:0,status_text:'Uploaded entry #'+id});
      addLog('Cloud uploaded entry #'+id);
      loadCloudHistory();
    }else{
      document.getElementById('cloudStat').textContent='Rejected by ThingSpeak (resp='+txt+')';
    }
  }catch(e){
    document.getElementById('cloudStat').textContent='Cloud error: '+e.message;
  }finally{
    webUploading=false;
  }
}

async function toggleCloud(){
  if(usbPort){
    webCloudAuto=!webCloudAuto;
    renderCloudUI({enabled:webCloudAuto,last_entry_id:webLastEntry,upload_count:webUploadCount,next_upload_in:0,status_text:webCloudAuto?'Web Serial auto-upload ON':'Auto-upload paused'});
    return;
  }
  try{
    const r=await fetch(baseUrl()+'/api/cloud/toggle',{method:'POST'});
    const d=await r.json();
    if(d.cloud)renderCloudUI(d.cloud);
    addLog(d.message||'Toggled cloud sync');
  }catch(e){
    addLog('Cloud toggle failed: not connected');
  }
}

async function uploadCloudNow(){
  if(usbPort){
    await uploadDirectToThingSpeak(lastSnap,true);
    return;
  }
  try{
    const r=await fetch(baseUrl()+'/api/cloud/upload',{method:'POST'});
    const d=await r.json();
    if(d.cloud)renderCloudUI(d.cloud);
    if(d.message)addLog('Cloud -> '+d.message);
    if(d.ok)loadCloudHistory();
  }catch(e){
    addLog('Cloud upload failed: not connected');
  }
}

async function loadCloudHistory(){
  const box=document.getElementById('cloudFeed');
  box.textContent='Loading ThingSpeak feed...';
  try{
    let data;
    const bu=baseUrl();
    if(!usbPort&&(bu.includes('localhost')||bu.includes('127.0.0.1'))){
      const r=await fetch(bu+'/api/cloud/history',{cache:'no-store'});
      data=await r.json();
    }else{
      const r=await fetch(`https://api.thingspeak.com/channels/${TS_CHANNEL}/feeds.json?api_key=${TS_READ}&results=6`,{cache:'no-store'});
      data=await r.json();
    }
    if(data.error)throw new Error(data.error);
    const feeds=(data.feeds||[]).slice().reverse();
    if(!feeds.length){box.textContent='No cloud entries yet.';return;}
    box.innerHTML=feeds.map(f=>{
      const tm=f.created_at?new Date(f.created_at).toLocaleTimeString():'';
      const parts=[
        f.field1!==undefined&&f.field1!==null?'Gas:'+f.field1:null,
        f.field2!==undefined&&f.field2!==null?'D:'+f.field2:null,
        f.field3!==undefined&&f.field3!==null?'T:'+f.field3+'C':null,
        f.field4!==undefined&&f.field4!==null?'H:'+f.field4+'%':null,
      ].filter(Boolean).join(' ');
      return `<div>#${f.entry_id} [${tm}] ${parts||'--'}</div>`;
    }).join('');
  }catch(e){
    box.textContent='Cloud feed unavailable (needs internet): '+e.message;
  }
}

async function saveWifi(){
  const ssid=document.getElementById('wifiSsid').value.trim();
  const pass=document.getElementById('wifiPass').value;
  if(!ssid){addLog('Enter Wi-Fi SSID');return;}
  if(usbPort){await writeUsb(`WIFI:${ssid},${pass}\n`);addLog('Sent Wi-Fi config over USB');return;}
  try{
    const r=await fetch(`${baseUrl()}/api/wifi?ssid=${encodeURIComponent(ssid)}&pass=${encodeURIComponent(pass)}`,{method:'POST'});
    const d=await r.json();
    addLog('Wi-Fi -> '+(d.message||'Saved'));
  }catch(e){addLog('Wi-Fi save failed');}
}

async function clearWifi(){
  if(usbPort){await writeUsb('WIFI:\n');addLog('Cleared Wi-Fi over USB');return;}
  try{
    const r=await fetch(`${baseUrl()}/api/wifi?ssid=&pass=`,{method:'POST'});
    const d=await r.json();
    addLog('Wi-Fi -> '+(d.message||'AP Only'));
  }catch(e){addLog('Wi-Fi clear failed');}
}

function applyData(d){
  lastSnap=d;
  if(d.cloud)renderCloudUI(d.cloud);
  const staEl=document.getElementById('staInfo');
  if(staEl)staEl.textContent=d.wifi_sta?`Connected (${d.sta_ssid} @ ${d.sta_ip})`:(d.sta_ssid?`Connecting to ${d.sta_ssid}...`:'AP Only');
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
  if(usbPort&&!d.wifi_sta){
    const elapsed=(Date.now()-webLastUpload)/1000;
    const nextIn=webCloudAuto&&webLastUpload>0?Math.max(0,Math.ceil(16-elapsed)):0;
    renderCloudUI({
      enabled:webCloudAuto,
      last_entry_id:webLastEntry,
      upload_count:webUploadCount,
      next_upload_in:nextIn,
      status_text:webCloudAuto?(webLastEntry?'Uploaded entry #'+webLastEntry:'Web Serial sync ready'):'Auto-upload paused'
    });
    if(webCloudAuto&&(webLastUpload===0||elapsed>=16||(webLastMode!==null&&webLastMode!==d.mode&&elapsed>=15.2))){
      uploadDirectToThingSpeak(d,false);
    }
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
loadCloudHistory();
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

String jsonEsc(const String& s) {
  String out;
  out.reserve(s.length() + 4);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if (c == '\n') out += ' ';
    else if (c >= 32) out += c;
  }
  return out;
}

String urlEncode(const String& s) {
  String out;
  const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    unsigned char c = (unsigned char)s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out += (char)c;
    } else if (c == ' ') {
      out += '+';
    } else {
      out += '%';
      out += hex[(c >> 4) & 0xF];
      out += hex[c & 0xF];
    }
  }
  return out;
}

void saveWifiEeprom() {
  EEPROM.begin(128);
  EEPROM.write(0, 0x57);
  EEPROM.write(1, 0x54);
  for (int i = 0; i < 33; i++) EEPROM.write(2 + i, i < (int)staSsid.length() ? (uint8_t)staSsid[i] : 0);
  for (int i = 0; i < 65; i++) EEPROM.write(35 + i, i < (int)staPass.length() ? (uint8_t)staPass[i] : 0);
  EEPROM.commit();
}

void loadWifiEeprom() {
  EEPROM.begin(128);
  if (EEPROM.read(0) == 0x57 && EEPROM.read(1) == 0x54) {
    char sb[34] = {0}, pb[66] = {0};
    for (int i = 0; i < 32; i++) sb[i] = (char)EEPROM.read(2 + i);
    for (int i = 0; i < 64; i++) pb[i] = (char)EEPROM.read(35 + i);
    staSsid = String(sb);
    staPass = String(pb);
  }
  if (!staSsid.length() && strlen(DEFAULT_STA_SSID) > 0) {
    staSsid = String(DEFAULT_STA_SSID);
    staPass = String(DEFAULT_STA_PASS);
  }
}

String configureWifiSta(const String& ssid, const String& pass, bool save) {
  staSsid = ssid;
  staSsid.trim();
  staPass = pass;
  if (staSsid.length() > 32) staSsid = staSsid.substring(0, 32);
  if (staPass.length() > 64) staPass = staPass.substring(0, 64);
  if (save) saveWifiEeprom();

  if (!staSsid.length()) {
    WiFi.disconnect(false);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    cloudStatus = "Wi-Fi AP only (use live_bridge.py or set Wi-Fi)";
    return "Switched to AP Only";
  }

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);
  WiFi.setAutoReconnect(true);
  WiFi.begin(staSsid.c_str(), staPass.c_str());
  cloudStatus = "Connecting to " + staSsid + "...";
  return "Connecting to " + staSsid;
}

String buildCloudJson() {
  bool staOk = (WiFi.status() == WL_CONNECTED);
  int nextIn = 0;
  if (staOk && cloudEnabled && cloudHasUploaded) {
    unsigned long el = millis() - lastCloudMs;
    if (el < TS_AUTO_MS) nextIn = (int)((TS_AUTO_MS - el + 999) / 1000);
  }
  return "{\"enabled\":" + String(cloudEnabled ? "true" : "false") +
         ",\"source\":\"esp8266\",\"channel_id\":\"" + String(TS_CHANNEL_ID) +
         "\",\"channel_url\":\"" + String(TS_CHANNEL_URL) +
         "\",\"interval_sec\":" + String((int)(TS_AUTO_MS / 1000)) +
         ",\"last_entry_id\":" + (lastEntryId > 0 ? String(lastEntryId) : String("null")) +
         ",\"upload_count\":" + String(cloudCount) +
         ",\"next_upload_in\":" + String(nextIn) +
         ",\"esp_sta\":" + String(staOk ? "true" : "false") +
         ",\"status_text\":\"" + jsonEsc(cloudStatus) + "\"}";
}

bool uploadThingSpeak(bool force, String& outMsg) {
  if (WiFi.status() != WL_CONNECTED) {
    outMsg = staSsid.length() ? ("Waiting for Wi-Fi: " + staSsid) : "No router Wi-Fi configured (use live_bridge.py)";
    cloudStatus = outMsg;
    return false;
  }
  unsigned long now = millis();
  if (cloudHasUploaded && (now - lastCloudMs) < TS_MIN_MS) {
    unsigned long waitS = (TS_MIN_MS - (now - lastCloudMs) + 999) / 1000;
    outMsg = "ThingSpeak 15s limit: wait " + String(waitS) + "s";
    if (force) cloudStatus = outMsg;
    return false;
  }

  String body = "api_key=" + String(TS_WRITE_KEY);
  body += "&field1=" + String(mq2Raw);
  body += "&field2=" + (distCm >= 0.0f ? String(distCm, 1) : String("-1"));
  if (dhtOk) {
    body += "&field3=" + String(tempC, 1);
    body += "&field4=" + String(humPct, 1);
  }
  body += "&field5=" + String((int)mode);
  String st = String(modeName(mode)) + " | D=" + (distCm >= 0.0f ? (String(distCm, 1) + "cm") : "--") +
              " | Gas=" + String(mq2Raw) + " | " + eventText;
  body += "&status=" + urlEncode(st);

  WiFiClient client;
  HTTPClient http;
  http.setTimeout(1500);
  if (!http.begin(client, "http://api.thingspeak.com/update")) {
    outMsg = "Cloud HTTP init failed";
    cloudStatus = outMsg;
    return false;
  }
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  int code = http.POST(body);
  String resp = http.getString();
  resp.trim();
  http.end();

  long id = resp.toInt();
  if (code == 200 && id > 0) {
    lastCloudMs = millis();
    cloudHasUploaded = true;
    lastEntryId = id;
    cloudCount++;
    lastCloudMode = mode;
    outMsg = "Uploaded entry #" + String(id);
    cloudStatus = outMsg;
    Serial.printf("[CLOUD] %s\n", outMsg.c_str());
    return true;
  }
  outMsg = "ThingSpeak error (HTTP " + String(code) + ", resp=" + resp + ")";
  cloudStatus = outMsg;
  Serial.printf("[CLOUD] %s\n", outMsg.c_str());
  return false;
}

String buildStatusJson() {
  unsigned long now = millis(), el = now - bootMs;
  int wUp = el < 20000UL ? (int)((20000UL - el + 999) / 1000) : 0;
  int wrn = (mode == WARNING && now >= warnMs && now - warnMs < 10000UL) ? (int)((10000UL - (now - warnMs) + 999) / 1000) : 0;
  bool staOk = (WiFi.status() == WL_CONNECTED);
  return "{\"mode\":\"" + String(modeName(mode)) + "\",\"dist\":" + String(distCm, 1) +
         ",\"gas\":" + String(mq2Raw) + ",\"warmup\":" + String(wUp) +
         ",\"warn\":" + String(wrn) + ",\"dht\":" + String(dhtOk ? "true" : "false") +
         ",\"temp\":" + String(dhtOk ? tempC : 0.0f, 1) + ",\"hum\":" + String(dhtOk ? humPct : 0.0f, 1) +
         ",\"lcd\":\"" + (lcdAddr ? ("0x" + String(lcdAddr, HEX)) : "None") +
         "\",\"lcd1\":\"" + jsonEsc(String(lcd1)) + "\",\"lcd2\":\"" + jsonEsc(String(lcd2)) +
         "\",\"grn\":" + String(grnOn ? "true" : "false") +
         ",\"red\":" + String(redOn ? "true" : "false") +
         ",\"buz\":" + String(buzOn ? "true" : "false") +
         ",\"wifi_sta\":" + String(staOk ? "true" : "false") +
         ",\"sta_ssid\":\"" + jsonEsc(staSsid) +
         "\",\"sta_ip\":\"" + (staOk ? WiFi.localIP().toString() : String("")) +
         "\",\"cloud\":" + buildCloudJson() +
         ",\"event\":\"" + jsonEsc(eventText) + "\"}";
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

  loadWifiEeprom();
  configureWifiSta(staSsid, staPass, false);

  server.enableCORS(true);
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/status", HTTP_GET, []() { server.send(200, "application/json", buildStatusJson()); });
  server.on("/api/pin", HTTP_POST, []() {
    String msg = checkPin(server.arg("code"));
    server.send(200, "application/json", "{\"message\":\"" + jsonEsc(msg) + "\"}");
  });
  server.on("/api/wifi", HTTP_POST, []() {
    String msg = configureWifiSta(server.arg("ssid"), server.arg("pass"), true);
    server.send(200, "application/json", "{\"ok\":true,\"message\":\"" + jsonEsc(msg) + "\"}");
  });
  server.on("/api/cloud/upload", HTTP_POST, []() {
    String msg;
    bool ok = uploadThingSpeak(true, msg);
    server.send(200, "application/json",
                "{\"ok\":" + String(ok ? "true" : "false") +
                ",\"entry_id\":" + (lastEntryId > 0 ? String(lastEntryId) : String("null")) +
                ",\"message\":\"" + jsonEsc(msg) +
                "\",\"cloud\":" + buildCloudJson() + "}");
  });
  server.on("/api/cloud/toggle", HTTP_POST, []() {
    String arg = server.arg("enabled");
    if (arg == "1" || arg == "true") cloudEnabled = true;
    else if (arg == "0" || arg == "false") cloudEnabled = false;
    else cloudEnabled = !cloudEnabled;
    String msg = cloudEnabled ? "Auto-upload enabled" : "Auto-upload paused";
    cloudStatus = msg;
    server.send(200, "application/json",
                "{\"ok\":true,\"enabled\":" + String(cloudEnabled ? "true" : "false") +
                ",\"message\":\"" + msg + "\",\"cloud\":" + buildCloudJson() + "}");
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
      else if (rxLine.equalsIgnoreCase("CLOUD")) {
        String msg;
        uploadThingSpeak(true, msg);
        Serial.println(msg);
      } else if (rxLine.startsWith("WIFI:")) {
        String rest = rxLine.substring(5);
        int comma = rest.indexOf(',');
        if (comma < 0) Serial.println(configureWifiSta(rest, "", true));
        else Serial.println(configureWifiSta(rest.substring(0, comma), rest.substring(comma + 1), true));
      } else if (rxLine.equalsIgnoreCase("HELP")) {
        Serial.println("Commands: 7777# | PIN:7777 | STATUS | JSON | CLOUD | WIFI:SSID,PASS");
      } else if (rxLine.startsWith("PIN:")) Serial.println(checkPin(rxLine.substring(4)));
      else if (rxLine.endsWith("#")) Serial.println(checkPin(rxLine.substring(0, rxLine.length() - 1)));
      rxLine = "";
    } else if (rxLine.length() < 120) rxLine += c;
  }

  updateSensors(now);
  updateOutputs(now);
  updateLcdText(now);

  if (cloudEnabled && WiFi.status() == WL_CONNECTED) {
    bool modeChanged = cloudHasUploaded && (mode != lastCloudMode) && (now - lastCloudMs >= TS_MIN_MS);
    if (!cloudHasUploaded || modeChanged || (now - lastCloudMs >= TS_AUTO_MS)) {
      String msg;
      uploadThingSpeak(false, msg);
    }
  }

  if (now - tLog >= 2000UL) {
    tLog = now;
    Serial.printf("[LOG] %s | D=%.1fcm | T=%.1fC H=%.0f%% | Gas=%d\n", modeName(mode), distCm, tempC, humPct, mq2Raw);
  }
  yield();
}
