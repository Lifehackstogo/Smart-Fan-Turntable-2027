
#include <WiFi.h>
#include <WebServer.h>
#include <esp_arduino_version.h>

// ==========================================
// LIFEHACKSTOGO
// SMART FAN TURNTABLE 2027
// ==========================================

const char* ssid = "Lifehackstogo-Turntable";
const char* password = "12345678";

WebServer server(80);

// ---------- PIN CONFIGURATION ----------

const int motorPins[4] = {16, 17, 18, 19};

const int RED = 21;
const int YELLOW = 22;
const int GREEN = 23;

const int BUZZER = 25;
const int FAN = 26;
const int TACHO = 34;
const int SENSOR = 35;

// ---------- STEPPER MOTOR ----------

const long STEPS_PER_REV = 4096;

const int sequence[8][4] = {
  {1,0,0,0},
  {1,1,0,0},
  {0,1,0,0},
  {0,1,1,0},
  {0,0,1,0},
  {0,0,1,1},
  {0,0,0,1},
  {1,0,0,1}
};

long position = 0;
long target = 0;
long homeSteps = 0;

int stepIndex = 0;
int motorSpeed = 60;

unsigned long lastStep = 0;

bool referenced = false;
bool moving = false;
bool homing = false;
bool sensorReleased = false;
bool autoMode = true;

String statusText = "READY";

// ---------- FAN ----------

int fanPercent = 0;
int autoFanPercent = 100;

volatile unsigned long pulses = 0;

unsigned long lastRPM = 0;
unsigned long rpm = 0;

void IRAM_ATTR countPulse() {
  pulses++;
}

// ---------- PWM COMPATIBILITY ----------

void setupPWM() {

#if ESP_ARDUINO_VERSION_MAJOR >= 3

  ledcAttach(FAN, 25000, 8);
  ledcAttach(BUZZER, 2000, 8);

#else

  ledcSetup(0, 25000, 8);
  ledcAttachPin(FAN, 0);

  ledcSetup(4, 2000, 8);
  ledcAttachPin(BUZZER, 4);

#endif
}

void setFan(int percent) {

  fanPercent = constrain(percent, 0, 100);

  // BC140 inverts PWM signal
  int duty = 255 - (fanPercent * 255 / 100);

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(FAN, duty);
#else
  ledcWrite(0, duty);
#endif
}

void buzzerOutput(bool on) {

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(BUZZER, on ? 128 : 0);
#else
  ledcWrite(4, on ? 128 : 0);
#endif
}

// ---------- NON-BLOCKING BUZZER ----------

int beepRemaining = 0;
bool beepOn = false;

unsigned long beepTime = 0;

void beep(int count) {
  beepRemaining = count;
  beepOn = false;
  buzzerOutput(false);
  beepTime = millis();
}

void updateBuzzer() {

  if (beepRemaining <= 0) return;

  unsigned long now = millis();

  if (!beepOn && now - beepTime >= 120) {
    buzzerOutput(true);
    beepOn = true;
    beepTime = now;
  }

  else if (beepOn && now - beepTime >= 180) {
    buzzerOutput(false);
    beepOn = false;
    beepRemaining--;
    beepTime = now;
  }
}

// ---------- TRAFFIC LIGHT ----------

void traffic(int color) {

  digitalWrite(RED, color == 0);
  digitalWrite(YELLOW, color == 1);
  digitalWrite(GREEN, color == 2);
}

// ---------- SENSOR ----------

bool metalDetected() {
  return digitalRead(SENSOR) == LOW;
}

// ---------- MOTOR CONTROL ----------

void releaseMotor() {

  for (int i = 0; i < 4; i++) {
    digitalWrite(motorPins[i], LOW);
  }
}

void motorStep(int direction) {

  stepIndex = (stepIndex + direction + 8) % 8;

  for (int i = 0; i < 4; i++) {
    digitalWrite(motorPins[i],
                 sequence[stepIndex][i]);
  }

  position += direction;
}

float currentAngle() {

  long p = position % STEPS_PER_REV;

  if (p < 0) p += STEPS_PER_REV;

  return p * 360.0 / STEPS_PER_REV;
}

void stopAll() {

  if (homing || moving) {
    referenced = false;
  }

  moving = false;
  homing = false;

  releaseMotor();
  setFan(0);
  traffic(0);

  beepRemaining = 0;
  beepOn = false;
  buzzerOutput(false);

  statusText = "STOPPED";

  Serial.println("STOP ALL");
}

void finishPosition() {

  moving = false;

  releaseMotor();

  statusText = "POSITION REACHED";

  traffic(2);
  beep(2);

  if (autoMode) {
    setFan(autoFanPercent);
  }

  Serial.println("POSITION REACHED");
}

void startHome() {

  moving = false;
  homing = true;
  referenced = false;

  homeSteps = 0;

  sensorReleased = !metalDetected();

  setFan(0);
  traffic(1);
  beep(1);

  statusText = "AUTO HOME";

  Serial.println("AUTO HOME STARTED");
}

void finishHome() {

  homing = false;
  referenced = true;

  position = 0;
  target = 0;

  releaseMotor();
  setFan(0);

  traffic(0);
  beep(2);

  statusText = "HOME OK - ZERO";

  Serial.println("HOME OK - ZERO");
}

void startMovement(long newTarget) {

  if (!referenced || homing || moving) return;

  target = newTarget;

  setFan(0);

  if (position == target) {
    finishPosition();
    return;
  }

  moving = true;

  traffic(1);
  beep(1);

  statusText = "POSITIONING";
}

void updateMotor() {

  if (!moving && !homing) return;

  unsigned long interval =
    map(motorSpeed, 10, 100, 4500, 1500);

  if (homing) interval = 3500;

  unsigned long now = micros();

  if (now - lastStep < interval) return;

  lastStep = now;

  if (homing) {

    if (!sensorReleased && !metalDetected()) {

      sensorReleased = true;

      Serial.println("SENSOR RELEASED");
    }

    if (sensorReleased && metalDetected()) {

      Serial.println("METAL DETECTED");

      finishHome();
      return;
    }

    motorStep(1);
    homeSteps++;

    // Maximum two revolutions
    if (homeSteps >= STEPS_PER_REV * 2) {

      stopAll();

      referenced = false;
      statusText = "HOME ERROR";

      beep(3);

      Serial.println("HOME ERROR");
    }

    return;
  }

  if (position == target) {

    finishPosition();
    return;
  }

  motorStep(target > position ? 1 : -1);

  if (position == target) {
    finishPosition();
  }
}

// ---------- RPM MEASUREMENT ----------

void updateRPM() {

  unsigned long now = millis();
  unsigned long elapsed = now - lastRPM;

  if (elapsed < 1000) return;

  noInterrupts();
  unsigned long measured = pulses;
  pulses = 0;
  interrupts();

  // Two pulses per revolution
  rpm = measured * 30000UL / elapsed;

  lastRPM = now;
}

// ---------- WEB INTERFACE ----------

const char webpage[] PROGMEM = R"HTML(

<!DOCTYPE html>
<html>
<head>

<meta name="viewport"
content="width=device-width, initial-scale=1">

<title>SMART TURBO TURNTABLE 2027</title>

<style>

* {
  box-sizing:border-box;
}

body {
  background:#080d16;
  color:white;
  font-family:Arial,sans-serif;
  text-align:center;
  margin:0;
  padding:12px;
}

main {
  max-width:540px;
  margin:auto;
}

h2 {
  font-size:21px;
  margin-bottom:5px;
}

.brand {
  color:#94a3b8;
  letter-spacing:3px;
  font-size:12px;
}

.card {
  background:#151e2d;
  border-radius:14px;
  padding:16px;
  margin:12px 0;
}

.display {
  display:flex;
  gap:10px;
}

.reading {
  flex:1;
  background:#202c3e;
  border-radius:10px;
  padding:12px;
}

.value {
  color:#38bdf8;
  font-size:34px;
  font-weight:bold;
}

.small {
  font-size:12px;
  color:#aab8ca;
}

button {
  background:#1755df;
  color:white;
  border:0;
  border-radius:8px;
  padding:13px 10px;
  margin:4px;
  font-weight:bold;
  cursor:pointer;
}

.full {
  width:96%;
}

.home {
  background:#00aa85;
}

.stop {
  background:#e33445;
}

.orange {
  background:#e87522;
}

.active {
  background:#00aa85;
}

input[type=number] {
  width:100px;
  font-size:20px;
  padding:8px;
  border-radius:7px;
  border:0;
}

input[type=range] {
  width:95%;
}

.lamps {
  display:flex;
  justify-content:center;
  gap:18px;
  margin:18px;
}

.lamp {
  width:34px;
  height:34px;
  border-radius:50%;
  opacity:0.2;
}

.lamp.on {
  opacity:1;
  box-shadow:0 0 15px currentColor;
}

#red {
  background:#ff3030;
  color:#ff3030;
}

#yellow {
  background:#ffda00;
  color:#ffda00;
}

#green {
  background:#00ee55;
  color:#00ee55;
}

#status {
  font-size:19px;
  font-weight:bold;
  color:#38bdf8;
  margin:10px;
}

</style>
</head>

<body>
<main>

<h2>SMART TURBO TURNTABLE 2027</h2>

<div class="brand">LIFEHACKSTOGO</div>

<div class="card">

  <div class="display">

    <div class="reading">
      <div class="small">POSITION</div>
      <div class="value" id="angle">0.0&deg;</div>
    </div>

    <div class="reading">
      <div class="small">FAN SPEED</div>
      <div class="value" id="rpm">0</div>
      <div class="small">RPM</div>
    </div>

  </div>

  <div class="lamps">
    <div class="lamp on" id="red"></div>
    <div class="lamp" id="yellow"></div>
    <div class="lamp" id="green"></div>
  </div>

  <div id="status">READY</div>
  <div id="reference">NOT REFERENCED</div>
  <p id="metal">NO METAL</p>

  <button class="full home"
    onclick="cmd('/home')">
    AUTO HOME
  </button>

  <button class="full stop"
    onclick="cmd('/stop')">
    STOP ALL
  </button>

</div>

<div class="card">

  <b>ABSOLUTE POSITION</b>

  <p>
    <input id="degree" type="number"
      min="0" max="360" value="90">

    <button onclick="absoluteMove(
      document.getElementById('degree').value)">
      GO
    </button>
  </p>

  <button onclick="absoluteMove(0)">0&deg;</button>
  <button onclick="absoluteMove(90)">90&deg;</button>
  <button onclick="absoluteMove(180)">180&deg;</button>
  <button onclick="absoluteMove(270)">270&deg;</button>
  <button onclick="absoluteMove(360)">360&deg;</button>

</div>

<div class="card">

  <b>RELATIVE MOVEMENT</b>

  <p>
    <button onclick="relativeMove(-90)">-90&deg;</button>
    <button onclick="relativeMove(-10)">-10&deg;</button>
    <button onclick="relativeMove(10)">+10&deg;</button>
    <button onclick="relativeMove(90)">+90&deg;</button>
  </p>

</div>

<div class="card">

  <b>MOTOR SPEED: <span id="speed">60</span>%</b>

  <p>
    <input type="range"
      min="10" max="100" value="60"
      oninput="document.getElementById('speed').innerText=this.value"
      onchange="cmd('/speed?v='+this.value)">
  </p>

  <button class="full orange"
    onclick="absoluteMove(0)">
    RETURN TO ZERO
  </button>

</div>

<div class="card">

  <b>TURBO FAN CONTROL</b>

  <p>
    <button id="auto"
      onclick="cmd('/mode?v=1')">
      AUTO MODE
    </button>

    <button id="manual"
      onclick="cmd('/mode?v=0')">
      MANUAL MODE
    </button>
  </p>

  <p>
    <button id="fan0" onclick="fan(0)">OFF</button>
    <button id="fan30" onclick="fan(30)">30%</button>
    <button id="fan60" onclick="fan(60)">60%</button>
    <button id="fan100" onclick="fan(100)">MAX</button>
  </p>

  <div id="fanStatus">FAN: OFF</div>

</div>

</main>

<script>

async function cmd(url) {

  try {

    const response = await fetch(url);
    const message = await response.text();

    if (!response.ok) alert(message);

    update();

  } catch(e) {

    document.getElementById('status')
      .innerText = 'CONNECTION LOST';
  }
}

function absoluteMove(v) {
  cmd('/absolute?v=' + v);
}

function relativeMove(v) {
  cmd('/relative?v=' + v);
}

function fan(v) {
  cmd('/fan?v=' + v);
}

async function update() {

  try {

    const response = await fetch('/status',
      {cache:'no-store'});

    const s = await response.json();

    document.getElementById('angle').innerText =
      s.angle.toFixed(1) + '\u00B0';

    document.getElementById('rpm').innerText = s.rpm;

    document.getElementById('status').innerText =
      s.status;

    document.getElementById('reference').innerText =
      s.ref ? 'REFERENCED' : 'NOT REFERENCED';

    const metal = document.getElementById('metal');

    metal.innerText =
      s.metal ? 'METAL DETECTED' : 'NO METAL';

    metal.style.color =
      s.metal ? '#00e5bb' : '#ffbd39';

    ['red','yellow','green'].forEach((id,i)=>{
      document.getElementById(id)
        .classList.toggle('on',s.lamp===i);
    });

    document.getElementById('auto')
      .classList.toggle('active',s.auto);

    document.getElementById('manual')
      .classList.toggle('active',!s.auto);

    [0,30,60,100].forEach(v=>{
      document.getElementById('fan'+v)
        .classList.toggle('active',s.fan===v);
    });

    document.getElementById('fanStatus').innerText =
      'FAN: ' + s.fan + '%' +
      (s.auto ? ' | AUTO TARGET: ' + s.autoFan + '%' : '');

  } catch(e) {

    document.getElementById('status')
      .innerText = 'CONNECTION LOST';
  }
}

setInterval(update,500);
update();

</script>

</body>
</html>

)HTML";

// ---------- WEB SERVER ----------

void replyOK() {
  server.send(200, "text/plain", "OK");
}

bool movementAllowed() {

  if (moving || homing) {

    server.send(409, "text/plain", "Motor busy");
    return false;
  }

  if (!referenced) {

    server.send(409, "text/plain",
                "Run AUTO HOME first");

    return false;
  }

  return true;
}

void setupServer() {

  server.on("/", []() {
    server.send_P(200, "text/html", webpage);
  });

  server.on("/home", []() {

    if (moving || homing) {

      server.send(409, "text/plain", "Motor busy");
      return;
    }

    startHome();
    replyOK();
  });

  server.on("/stop", []() {
    stopAll();
    replyOK();
  });

  server.on("/absolute", []() {

    if (!movementAllowed()) return;

    float angle = server.arg("v").toFloat();

    angle = constrain(angle, 0.0f, 360.0f);

    long steps =
      lround(angle * STEPS_PER_REV / 360.0);

    long base =
      position - (position % STEPS_PER_REV);

    if (position < 0 &&
        position % STEPS_PER_REV != 0) {
      base -= STEPS_PER_REV;
    }

    startMovement(base + steps);

    replyOK();
  });

  server.on("/relative", []() {

    if (!movementAllowed()) return;

    float angle = server.arg("v").toFloat();

    angle = constrain(angle, -360.0f, 360.0f);

    long steps =
      lround(angle * STEPS_PER_REV / 360.0);

    startMovement(position + steps);

    replyOK();
  });

  server.on("/speed", []() {

    motorSpeed =
      constrain(server.arg("v").toInt(), 10, 100);

    replyOK();
  });

  server.on("/mode", []() {

    autoMode = server.arg("v").toInt() == 1;

    setFan(0);

    if (!moving && !homing) {
      traffic(0);
      statusText = "READY";
    }

    replyOK();
  });

  server.on("/fan", []() {

    int requested =
      constrain(server.arg("v").toInt(), 0, 100);

    if (autoMode) {

      autoFanPercent = requested;

      if (!moving && !homing &&
          statusText == "POSITION REACHED") {

        setFan(requested);
      }

    } else {

      if (moving || homing) {

        server.send(409, "text/plain",
                    "Wait until motor stops");
        return;
      }

      setFan(requested);

      traffic(requested > 0 ? 2 : 0);

      statusText =
        requested > 0 ? "MANUAL FAN" : "READY";
    }

    replyOK();
  });

  server.on("/status", []() {

    int lamp = digitalRead(GREEN) ? 2 :
               digitalRead(YELLOW) ? 1 : 0;

    String json = "{";

    json += "\"angle\":" + String(currentAngle(),1);
    json += ",\"rpm\":" + String(rpm);
    json += ",\"fan\":" + String(fanPercent);
    json += ",\"autoFan\":" + String(autoFanPercent);
    json += ",\"lamp\":" + String(lamp);

    json += ",\"status\":\"" + statusText + "\"";

    json += ",\"ref\":";
    json += referenced ? "true" : "false";

    json += ",\"metal\":";
    json += metalDetected() ? "true" : "false";

    json += ",\"auto\":";
    json += autoMode ? "true" : "false";

    json += "}";

    server.send(200, "application/json", json);
  });

  server.begin();
}

// ---------- SETUP ----------

void setup() {

  Serial.begin(115200);

  for (int i = 0; i < 4; i++) {

    pinMode(motorPins[i], OUTPUT);
    digitalWrite(motorPins[i], LOW);
  }

  pinMode(RED, OUTPUT);
  pinMode(YELLOW, OUTPUT);
  pinMode(GREEN, OUTPUT);

  pinMode(SENSOR, INPUT);
  pinMode(TACHO, INPUT);

  pinMode(FAN, OUTPUT);
  digitalWrite(FAN, HIGH);

  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, LOW);

  setupPWM();

  setFan(0);
  buzzerOutput(false);

  traffic(0);

  attachInterrupt(
    digitalPinToInterrupt(TACHO),
    countPulse,
    FALLING
  );

  lastRPM = millis();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, password);

  setupServer();

  Serial.println();
  Serial.println("SMART TURBO TURNTABLE 2027");
  Serial.println("SYSTEM READY");
  Serial.println(WiFi.softAPIP());

  beep(1);
}

// ---------- MAIN LOOP ----------

void loop() {

  server.handleClient();

  updateMotor();
  updateRPM();
  updateBuzzer();
}

