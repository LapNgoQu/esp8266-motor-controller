/*
 * ESP8266 Vibration Controller v1.1.0 — NodeMCU + Mini dual H-bridge (MX1508-type)
 * Target: ESP8266 Arduino Core 3.1.2, NodeMCU 1.0 (ESP-12E Module).
 * Libraries are built into ESP8266 Core.
 *
 * WIRING (disconnect power first):
 *   D1/GPIO5 -> IN1 (Motor A PWM); D2/GPIO4 -> IN3 (Motor B PWM).
 *   IN2, IN4 -> GND; each IN1, IN3 -> 10k pull-down resistor -> GND.
 *   MOTOR-A -> 5V vibration motor 1; MOTOR-B -> 5V vibration motor 2.
 *   D5/GPIO14 -> momentary MODE button -> GND (internal pull-up).
 *   Mini module + -> regulated 5V (adequate start current); - -> common GND.
 *   Power NodeMCU via USB; share GND with motor supply.
 *   No ENA/ENB; no 5V to ESP GPIO/3V3. Verify actual module marking/rating.
 *
 * AP: ESP8266-MOTOR-xxxxxx / 12345678; http://192.168.4.1
 * Web login: admin / 12345678. CHANGE BOTH passwords before use.
 * Home WiFi: configure 2.4GHz SSID/password in web UI; AP remains enabled.
 * Local HTTP only, no Internet exposure; EEPROM stores WiFi credentials in plaintext.
 * MODE short press: next mode; hold ~1 second: start/stop.
 * Reset always starts stopped. Loss of web connection does not stop motors.
 */

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <EEPROM.h>
#include <stddef.h>
#include <string.h>

constexpr uint8_t PWM_A = 5, PWM_B = 4, BTN_MODE = 14; // D1→IN1, D2→IN3, D5→MODE
constexpr uint16_t PWM_MAX = 1023;
constexpr uint16_t MIN_BEAT = 100, MAX_BEAT = 2000;
constexpr uint16_t DEAD_MS = 30;
constexpr uint32_t STORE_MAGIC = 0x56494231UL;
constexpr uint16_t EEPROM_BYTES = 256;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 35, LONG_PRESS_MS = 1000;
const char AP_PASSWORD[] = "12345678";
const char WEB_USER[] = "admin";
const char WEB_PASSWORD[] = "12345678";

struct Config {
  uint32_t magic;
  uint16_t beat;
  uint8_t mode, power;
  char ssid[33];
  char pass[65];
  uint32_t checksum;
};
static_assert(sizeof(Config) <= EEPROM_BYTES, "EEPROM size");

Config cfg{};
ESP8266WebServer server(80);
String apName;
bool running = false;
uint8_t activeMotor = 0; // 0=off, 1=M1, 2=M2
uint8_t stepIndex = 0;
bool onPhase = false;
uint32_t phaseStart = 0, phaseDuration = DEAD_MS;
bool wifiPending = false;
uint32_t wifiChangeAt = 0;
bool rawButton = HIGH, stableButton = HIGH, longHandled = false;
uint32_t rawChangedAt = 0, pressedAt = 0;

uint32_t checksum(const Config &c) {
  const uint8_t *p = reinterpret_cast<const uint8_t *>(&c);
  uint32_t h = 2166136261UL;
  for (size_t i = 0; i < offsetof(Config, checksum); ++i)
    h = (h ^ p[i]) * 16777619UL;
  return h;
}
void defaults() {
  memset(&cfg, 0, sizeof(cfg));
  cfg.magic = STORE_MAGIC;
  cfg.mode = 1; cfg.power = 80; cfg.beat = 500;
}
void loadConfig() {
  EEPROM.begin(EEPROM_BYTES);
  EEPROM.get(0, cfg);
  if (cfg.magic != STORE_MAGIC || cfg.checksum != checksum(cfg) ||
      cfg.mode < 1 || cfg.mode > 10 || cfg.power > 100 ||
      cfg.beat < MIN_BEAT || cfg.beat > MAX_BEAT ||
      cfg.ssid[32] != '\0' || cfg.pass[64] != '\0') defaults();
}
bool saveConfig() {
  cfg.checksum = checksum(cfg);
  EEPROM.put(0, cfg);
  return EEPROM.commit();
}

void allOff() {
  analogWrite(PWM_A, 0);
  analogWrite(PWM_B, 0);
  activeMotor = 0;
}
// Always clear both PWM inputs before applying PWM to exactly one.
void driveMotor(uint8_t motor) {
  allOff();
  if (!running || cfg.power == 0 || (motor != 1 && motor != 2)) return;
  const uint16_t duty = (uint32_t(cfg.power) * PWM_MAX + 50) / 100;
  analogWrite(motor == 1 ? PWM_A : PWM_B, duty);
  activeMotor = motor;
}
void stopRun() {
  running = false;
  onPhase = false;
  allOff();
}
void restartPattern() {
  allOff();
  stepIndex = 0;
  onPhase = false;
  phaseStart = millis();
  phaseDuration = DEAD_MS;
}
void startRun() {
  if (running) return;
  running = true;
  restartPattern();
}
void setMode(uint8_t m) {
  if (m < 1 || m > 10 || cfg.mode == m) return;
  cfg.mode = m;
  restartPattern(); // also leaves both motors off when stopped
}
uint8_t cycleLength() {
  switch (cfg.mode) {
    case 4: return 4;
    case 5: return 6;
    case 8: case 9: return 10;
    default: return 2;
  }
}
uint8_t stepMotor() {
  if (cfg.mode == 4) return stepIndex < 2 ? 1 : 2;
  if (cfg.mode == 5) return stepIndex < 3 ? 1 : 2;
  return stepIndex % 2 == 0 ? 1 : 2;
}
uint32_t scaledBeat(uint16_t percent) {
  // Keep every on-time at least 60 ms; base beat stays 100..2000 ms.
  uint32_t t = (uint32_t(cfg.beat) * percent) / 100;
  return t < 60 ? 60 : t;
}
uint32_t stepOnTime() {
  static const uint16_t ramp[] = {160, 130, 100, 75, 50};
  switch (cfg.mode) {
    case 2: return scaledBeat(50);
    case 3: return scaledBeat(200);
    case 4: case 5: return scaledBeat(60);
    case 6: return scaledBeat(stepIndex == 0 ? 50 : 150);
    case 7: return scaledBeat(stepIndex == 0 ? 150 : 50);
    case 8: return scaledBeat(ramp[stepIndex / 2]);
    case 9: return scaledBeat(ramp[4 - stepIndex / 2]);
    case 10: return scaledBeat(uint16_t(random(50, 201)));
    default: return cfg.beat;
  }
}
uint32_t stepGapTime() {
  if (cfg.mode == 4 || cfg.mode == 5) {
    uint32_t t = uint32_t(cfg.beat) * 35 / 100;
    return t < DEAD_MS ? DEAD_MS : t;
  }
  return DEAD_MS;
}
// Non-blocking state machine, rollover safe; every pulse has a real OFF gap.
void updatePattern(uint32_t now) {
  if (!running || uint32_t(now - phaseStart) < phaseDuration) return;
  if (!onPhase) {
    onPhase = true;
    phaseStart = now;
    phaseDuration = stepOnTime();
    driveMotor(stepMotor());
  } else {
    allOff();
    onPhase = false;
    phaseStart = now;
    phaseDuration = stepGapTime();
    stepIndex = (stepIndex + 1) % cycleLength();
  }
}
void updateButton(uint32_t now) {
  bool raw = digitalRead(BTN_MODE);
  if (raw != rawButton) { rawButton = raw; rawChangedAt = now; }
  if (raw != stableButton && uint32_t(now - rawChangedAt) >= BUTTON_DEBOUNCE_MS) {
    stableButton = raw;
    if (stableButton == LOW) { pressedAt = now; longHandled = false; }
    else if (!longHandled) {
      if (uint32_t(now - pressedAt) >= LONG_PRESS_MS) {
        if (running) stopRun(); else startRun();
      } else setMode(cfg.mode == 10 ? 1 : cfg.mode + 1);
      longHandled = true;
    }
  }
  if (stableButton == LOW && !longHandled &&
      uint32_t(now - pressedAt) >= LONG_PRESS_MS) {
    longHandled = true;
    if (running) stopRun(); else startRun();
  }
}

const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="vi"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP8266 Motor Control</title>
<style>
:root{color-scheme:dark;--bg:#0f172a;--card:#192438;--line:#31445e;--muted:#a9b9d0;--green:#42e3a8;--blue:#6da5ff}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:#eff5ff;font:16px system-ui,sans-serif}
main{max-width:610px;margin:auto;padding:22px 14px 32px}header{display:flex;justify-content:space-between;align-items:center;margin-bottom:20px;gap:12px}
h1{font-size:21px;margin:0}h2{font-size:17px;margin:0 0 12px}small,.muted{color:var(--muted);font-size:13px}
.pill{padding:6px 10px;border:1px solid var(--line);border-radius:20px;font-size:13px;white-space:nowrap}
.pill.ok{color:var(--green);border-color:#32654d}.panel{padding:16px;background:var(--card);border:1px solid var(--line);border-radius:16px;margin:12px 0}
.motors,.actions{display:grid;grid-template-columns:1fr 1fr;gap:10px}.motor{text-align:center;padding:18px 8px;border:1px solid var(--line);border-radius:14px;background:#121c2e;color:var(--muted)}
.motor b{display:block;color:#eef4ff;font-size:15px;margin:6px 0}.motor.active{border-color:var(--green);color:var(--green)}
.rotor{margin:0 auto;width:82px;height:82px;border:2px solid currentColor;border-radius:50%;padding:7px}
.rotor svg{width:100%;height:100%;color:inherit}.motor.active svg{animation:spin .48s linear infinite}@keyframes spin{to{transform:rotate(360deg)}}
.field{margin:14px 0}.field label,.labelrow{display:flex;align-items:center;justify-content:space-between;margin:0 0 8px;font-weight:600}
output{font-variant-numeric:tabular-nums;color:var(--green)}input,select,button{font:inherit}select,input[type=text],input[type=password]{width:100%;padding:11px;border:1px solid var(--line);border-radius:10px;background:#101b2e;color:#fff}
input[type=range]{width:100%;accent-color:var(--green);margin:4px 0}button{cursor:pointer;border:0;border-radius:10px;color:#eef5ff;background:#2b405e;padding:12px 8px;font-weight:700}
button:disabled{opacity:.5;cursor:default}.start{background:#26b780;color:#072c20}.stop{background:#bd334b}
.full{width:100%;margin-top:10px}#msg{min-height:20px;color:var(--muted);overflow-wrap:anywhere}#net{line-height:1.6;overflow-wrap:anywhere}
details summary{cursor:pointer;font-weight:700}footer{color:var(--muted);font-size:13px;line-height:1.55}
@media(prefers-reduced-motion:reduce){.motor.active svg{animation:none}}
</style></head>
<body><main><header><div><small>NodeMCU • Mini MX1508</small><h1>Motor Control</h1></div><span class="pill" id="link">Đang kết nối</span></header>
<section class="panel"><div class="motors">
<div class="motor" id="m1"><div class="rotor"><svg viewBox="0 0 64 64" fill="currentColor" aria-hidden="true"><g><ellipse cx="32" cy="17" rx="9" ry="13"/><ellipse cx="47" cy="32" rx="13" ry="9"/><ellipse cx="32" cy="47" rx="9" ry="13"/><ellipse cx="17" cy="32" rx="13" ry="9"/><circle cx="32" cy="32" r="7"/></g></svg></div><b>MOTOR 1</b><span id="s1">DỪNG</span></div>
<div class="motor" id="m2"><div class="rotor"><svg viewBox="0 0 64 64" fill="currentColor" aria-hidden="true"><g><ellipse cx="32" cy="17" rx="9" ry="13"/><ellipse cx="47" cy="32" rx="13" ry="9"/><ellipse cx="32" cy="47" rx="9" ry="13"/><ellipse cx="17" cy="32" rx="13" ry="9"/><circle cx="32" cy="32" r="7"/></g></svg></div><b>MOTOR 2</b><span id="s2">DỪNG</span></div>
</div><p id="state" class="muted" role="status">Đang đọc trạng thái...</p>
<div class="actions"><button id="start" class="start">▶ START</button><button id="stop" class="stop">■ STOP</button></div></section>
<section class="panel"><h2>Chế độ &amp; nhịp rung</h2>
<div class="field"><label for="mode">Chế độ hoạt động</label><select id="mode">
<option value="1">01 · Luân phiên đều</option><option value="2">02 · Nhịp nhanh</option><option value="3">03 · Nhịp chậm</option><option value="4">04 · Nhịp đôi</option><option value="5">05 · Nhịp ba</option><option value="6">06 · Ngắn – dài</option><option value="7">07 · Dài – ngắn</option><option value="8">08 · Tăng dần nhịp</option><option value="9">09 · Giảm dần nhịp</option><option value="10">10 · Ngẫu nhiên</option>
</select></div>
<div class="field"><label for="power">Công suất PWM <output id="powerOut">80%</output></label><input type="range" id="power" min="0" max="100" value="80"></div>
<div class="field"><label for="beat">Thời gian nhịp cơ sở <output id="beatOut">500 ms</output></label><input type="range" id="beat" min="100" max="2000" step="10" value="500"></div>
<button class="full" id="save">Lưu chế độ, PWM &amp; nhịp</button>
<p id="msg" role="status"></p></section>
<section class="panel"><details><summary>Kết nối Wi-Fi nhà (2.4 GHz)</summary><p id="net" class="muted">Đang đọc thông tin mạng...</p>
<form id="wifiForm"><div class="field"><label for="ssid">Tên Wi-Fi (SSID)</label><input id="ssid" type="text" maxlength="32" required autocomplete="off" placeholder="Nhập tên Wi-Fi"></div>
<div class="field"><label for="pass">Mật khẩu</label><input id="pass" type="password" maxlength="64" autocomplete="new-password" placeholder="Để trống nếu mạng mở"></div>
<button class="full" type="submit">Lưu &amp; kết nối Wi-Fi</button></form>
<button id="forget" class="full">Xóa cấu hình Wi-Fi nhà</button><p class="muted">AP vẫn hoạt động. Lưu Wi-Fi sẽ dừng motor.</p></details></section>
<footer>Nút MODE: bấm ngắn để đổi chế độ • giữ 1 giây để START/STOP.<br>Firmware v1.1.0 · Motor tự dừng sau khi khởi động lại. Trạng thái motor là lệnh PWM, không phải tốc độ đo thực tế.</footer>
</main><script>
'use strict';
const $=id=>document.getElementById(id);
let busy=false, editing=false, polling=false, failed=false, queue=Promise.resolve();
function showMessage(s){$('msg').textContent=s}
function paint(s){
 $('link').textContent='Đã kết nối';$('link').className='pill ok';
 for(let n=1;n<=2;n++){const on=s.active===n;$('m'+n).classList.toggle('active',on);$('s'+n).textContent=on?'ĐANG CHẠY':'DỪNG'}
 $('state').textContent=s.running?(s.power===0?'Đang chạy • PWM 0%':'Đang chạy • chế độ '+s.mode):'Đã dừng';
 if(!busy&&!editing){$('mode').value=String(s.mode);$('power').value=s.power;$('beat').value=s.beat;outputs()}
 $('net').textContent='AP: '+s.ap+' • '+s.ap_ip+' | Wi-Fi nhà: '+(s.sta_connected?s.sta_ip:(s.sta_configured?'Chưa kết nối':'Chưa cấu hình'));
 failed=false;
}
function outputs(){$('powerOut').value=$('power').value+'%';$('beatOut').value=$('beat').value+' ms'}
function offline(){if(!failed){showMessage('Mất kết nối. Motor có thể vẫn đang chạy; giữ nút MODE để dừng.');failed=true}
 $('link').textContent='Mất kết nối';$('link').className='pill';$('state').textContent='Không xác định được trạng thái motor';
 for(let n=1;n<=2;n++){$('m'+n).classList.remove('active');$('s'+n).textContent='KHÔNG RÕ'}}
async function request(path,data){
 const ctrl=new AbortController(),timer=setTimeout(()=>ctrl.abort(),3500);
 try{const opts={cache:'no-store',signal:ctrl.signal};
 if(data!==undefined){opts.method='POST';opts.headers={'X-Motor-Control':'1','Content-Type':'application/x-www-form-urlencoded'};opts.body=new URLSearchParams(data)}
 const r=await fetch(path,opts);if(!r.ok){const e=new Error((await r.text())||('HTTP '+r.status));e.http=true;throw e}return await r.json();
 }finally{clearTimeout(timer)}
}
let queued=0;
function command(path,data,message){
 queued++;busy=true;
 const task=queue.then(async()=>{
 try{const s=await request(path,data);paint(s);showMessage(message||'Đã cập nhật')}
 catch(e){if(!e.http)offline();else showMessage(e.message)}
 finally{queued--;busy=queued>0}
 });
 queue=task;return task;
}
async function poll(){if(busy||polling)return;polling=true;try{const s=await request('/api/status');if(!busy)paint(s)}catch(e){if(!busy)offline()}finally{polling=false}}
$('start').onclick=()=>command('/api/control',{run:'1'},'Đã bắt đầu');
$('stop').onclick=()=>command('/api/control',{run:'0'},'Đã dừng');
$('mode').onchange=()=>command('/api/control',{mode:$('mode').value});
for(const id of ['power','beat']){
 const el=$(id);
 el.addEventListener('input',()=>{editing=true;outputs()});
 el.addEventListener('change',()=>{editing=false;command('/api/control',{[id]:el.value})});
 el.addEventListener('blur',()=>{editing=false});
}
$('save').onclick=()=>command('/api/save',{},'Đã lưu vào bộ nhớ; lần khởi động sau vẫn dừng motor');
$('wifiForm').onsubmit=e=>{e.preventDefault();command('/api/wifi',{ssid:$('ssid').value,pass:$('pass').value},'Đã lưu Wi-Fi; chờ kết nối');$('pass').value=''};
$('forget').onclick=()=>{if(confirm('Xóa Wi-Fi nhà? AP vẫn hoạt động.'))command('/api/wifi',{ssid:'',pass:''},'Đã xóa Wi-Fi nhà')};
poll();setInterval(poll,250);
</script></body></html>)HTML";

bool authorize() {
  if (server.authenticate(WEB_USER, WEB_PASSWORD)) return true;
  server.requestAuthentication();
  return false;
}
bool authorizePost() {
  if (!authorize()) return false;
  if (server.header("X-Motor-Control") != "1") {
    server.send(403, "text/plain; charset=utf-8", "Forbidden");
    return false;
  }
  return true;
}
String statusJson() {
  String s; s.reserve(240);
  s += F("{\"running\":"); s += running ? "true" : "false";
  s += F(",\"active\":"); s += activeMotor;
  s += F(",\"mode\":"); s += cfg.mode;
  s += F(",\"power\":"); s += cfg.power;
  s += F(",\"beat\":"); s += cfg.beat;
  s += F(",\"ap\":\""); s += apName;
  s += F("\",\"ap_ip\":\""); s += WiFi.softAPIP().toString();
  s += F("\",\"sta_connected\":"); s += WiFi.status() == WL_CONNECTED ? "true" : "false";
  s += F(",\"sta_configured\":"); s += cfg.ssid[0] ? "true" : "false";
  s += F(",\"sta_ip\":\""); s += WiFi.localIP().toString();
  s += F("\"}"); return s;
}
void sendStatus() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", statusJson());
}
bool readIntArg(const char *name, int low, int high, int &out) {
  if (!server.hasArg(name)) return true;
  String v = server.arg(name);
  if (!v.length() || v.length() > 5) return false;
  for (size_t i = 0; i < v.length(); ++i)
    if (v[i] < '0' || v[i] > '9') return false;
  long n = v.toInt();
  if (n < low || n > high) return false;
  out = int(n); return true;
}
void handleControl() {
  if (!authorizePost()) return;
  int mode=cfg.mode, power=cfg.power, beat=cfg.beat, run=running?1:0;
  if (!readIntArg("mode",1,10,mode) || !readIntArg("power",0,100,power) ||
      !readIntArg("beat",MIN_BEAT,MAX_BEAT,beat) || !readIntArg("run",0,1,run)) {
    server.send(400,"text/plain; charset=utf-8","Giá trị không hợp lệ"); return;
  }
  if (!run) stopRun();
  const bool patternChanged = mode != cfg.mode || beat != cfg.beat;
  const bool powerChanged = power != cfg.power;
  cfg.mode=mode; cfg.beat=beat; cfg.power=power;
  if (patternChanged) restartPattern();
  else if (powerChanged && running && onPhase) driveMotor(stepMotor());
  if (run && !running) startRun();
  sendStatus();
}
void handleSave() {
  if (!authorizePost()) return;
  // Prevent a flash erase/write from extending an energized pulse.
  const bool wasRunning = running;
  allOff();
  bool ok = saveConfig();
  if (wasRunning) restartPattern();
  if (!ok) { server.send(500,"text/plain; charset=utf-8","Không lưu được EEPROM"); return; }
  sendStatus();
}
void applyHomeWiFi() {
  WiFi.disconnect(false); // keep AP alive; persistent(false) prevents SDK flash writes
  if (cfg.ssid[0]) {
    WiFi.setAutoReconnect(true);
    WiFi.begin(cfg.ssid,cfg.pass);
  } else WiFi.setAutoReconnect(false);
}
void handleWiFi() {
  if (!authorizePost()) return;
  if (!server.hasArg("ssid") || !server.hasArg("pass")) {
    server.send(400,"text/plain; charset=utf-8","Thiếu thông tin Wi-Fi"); return;
  }
  const String ssid=server.arg("ssid"), pass=server.arg("pass");
  bool hex64 = pass.length()==64;
  if (hex64) for(size_t i=0;i<pass.length();++i)
    if (!((pass[i]>='0'&&pass[i]<='9')||(pass[i]>='a'&&pass[i]<='f')||(pass[i]>='A'&&pass[i]<='F'))) hex64=false;
  if (ssid.length()>32 || (ssid.length()==0 && pass.length()!=0) ||
      (pass.length()!=0 && (pass.length()<8 || (pass.length()>63 && !hex64)))) {
    server.send(400,"text/plain; charset=utf-8","SSID tối đa 32 byte; mật khẩu 8–63 ký tự hoặc 64 ký tự hex; mạng mở để trống"); return;
  }
  stopRun();
  Config old=cfg;
  memset(cfg.ssid,0,sizeof(cfg.ssid)); memset(cfg.pass,0,sizeof(cfg.pass));
  ssid.toCharArray(cfg.ssid,sizeof(cfg.ssid)); pass.toCharArray(cfg.pass,sizeof(cfg.pass));
  if (!saveConfig()) { cfg=old; server.send(500,"text/plain; charset=utf-8","Không lưu được EEPROM"); return; }
  // Send reply before Wi-Fi changes channel/interface; AP client may reconnect.
  wifiPending=true; wifiChangeAt=millis();
  sendStatus();
}
void setup() {
  pinMode(PWM_A,OUTPUT); digitalWrite(PWM_A,LOW);
  pinMode(PWM_B,OUTPUT); digitalWrite(PWM_B,LOW);
  analogWriteRange(PWM_MAX); analogWriteFreq(500);
  allOff();
  pinMode(BTN_MODE,INPUT_PULLUP);
  rawButton=stableButton=digitalRead(BTN_MODE);
  // Ignore a held button at boot until released.
  longHandled=true; rawChangedAt=pressedAt=millis();
  Serial.begin(115200);
  loadConfig();
  randomSeed(ESP.getChipId() ^ micros());
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(true);
  apName="ESP8266-MOTOR-"+String(ESP.getChipId(),HEX);
  apName.toUpperCase();
  if (!WiFi.softAP(apName.c_str(),AP_PASSWORD)) Serial.println("AP startup failed");
  applyHomeWiFi();
  Serial.print("AP: "); Serial.println(apName);
  Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());

  server.collectHeaders("X-Motor-Control");
  server.on("/",HTTP_GET,[](){
    if(!authorize())return;
    server.sendHeader("Cache-Control","no-store");
    server.send_P(200,"text/html; charset=utf-8",PAGE);
  });
  server.on("/api/status",HTTP_GET,[](){if(authorize())sendStatus();});
  server.on("/api/control",HTTP_POST,handleControl);
  server.on("/api/save",HTTP_POST,handleSave);
  server.on("/api/wifi",HTTP_POST,handleWiFi);
  server.onNotFound([](){if(authorize())server.send(404,"text/plain","Not found");});
  server.begin();
}
void loop() {
  updateButton(millis());
  updatePattern(millis());
  server.handleClient();
  if (wifiPending && uint32_t(millis()-wifiChangeAt)>=350) {
    wifiPending=false; stopRun(); applyHomeWiFi();
  }
  yield();
}
