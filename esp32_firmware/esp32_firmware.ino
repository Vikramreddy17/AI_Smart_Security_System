#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <U8g2lib.h>

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0);

// WiFi AP Settings (Update these before flashing)
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

WebServer server(80);

// Pins
#define PIR_PIN 5
#define RED_LED 19
#define GREEN_LED 18
#define BUZZER 23

// State Machine
enum State { BOOT, WARMUP, IDLE, MOTION, CAPTURE, RESULT, RESTART };
State state = BOOT;
unsigned long stateTime = 0;
int motionCount = 0;

String name = "";
String conf = "";
bool isKnown = false;

// Web UI Data
String systemStatus = "SAFE";
String lastPerson = "None";
String confidence = "0";
String logs = "System Initialized";

// Hold Display System
bool hold = false;
unsigned long holdStart = 0;
int holdTime = 0;

// ===== DISPLAY =====
void show(String l1, String l2, int duration = 0) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB08_tr); 
  u8g2.drawStr(0, 25, l1.c_str());    
  u8g2.drawStr(0, 50, l2.c_str());
  u8g2.sendBuffer();

  if (duration > 0) {
    hold = true;
    holdTime = duration;
    holdStart = millis();
  }
}

// ===== BUZZER =====
void buzzerBeep() {
  for (int i = 0; i < 5; i++) {
    digitalWrite(BUZZER, HIGH);
    delay(200);
    digitalWrite(BUZZER, LOW);
    delay(200);
  }
}

// ===== WEB UI =====
String page = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>AI Security Dashboard</title>
<style>
  :root { --bg: #0f172a; --card-bg: #1e293b; --text-main: #f8fafc; --text-muted: #94a3b8; --accent: #38bdf8; --safe: #10b981; --alert: #ef4444; }
  body { background-color: var(--bg); color: var(--text-main); font-family: system-ui, sans-serif; margin: 0; padding: 20px; display: flex; justify-content: center; }
  .dashboard { width: 100%; max-width: 500px; display: flex; flex-direction: column; gap: 20px; }
  h1 { text-align: center; color: var(--accent); margin: 0; font-size: 1.8rem; text-transform: uppercase; letter-spacing: 2px; }
  .card { background: var(--card-bg); border-radius: 16px; padding: 20px; box-shadow: 0 4px 15px rgba(0,0,0,0.2); text-align: center; }
  .status-card { transition: all 0.3s ease; border: 2px solid transparent; }
  .status-safe { border-color: var(--safe); box-shadow: 0 0 20px rgba(16, 185, 129, 0.2); }
  .status-safe #status-text { color: var(--safe); }
  .status-alert { border-color: var(--alert); box-shadow: 0 0 20px rgba(239, 68, 68, 0.4); animation: pulse 1s infinite alternate; }
  .status-alert #status-text { color: var(--alert); }
  @keyframes pulse { 0% { box-shadow: 0 0 15px rgba(239, 68, 68, 0.3); transform: scale(1); } 100% { box-shadow: 0 0 35px rgba(239, 68, 68, 0.7); transform: scale(1.02); } }
  #status-text { font-size: 2.8rem; font-weight: 900; margin: 10px 0; letter-spacing: 2px; }
  .grid-2 { display: grid; grid-template-columns: 1fr 1fr; gap: 15px; }
  .info-box { background: rgba(0,0,0,0.2); border-radius: 12px; padding: 15px; box-shadow: inset 0 2px 4px rgba(0,0,0,0.1); }
  .label { color: var(--text-muted); font-size: 0.85rem; text-transform: uppercase; margin-bottom: 8px; display: block; letter-spacing: 1px; }
  .value { font-size: 1.4rem; font-weight: bold; }
  .log-container { background: #020617; border-radius: 12px; padding: 15px; height: 160px; overflow-y: auto; text-align: left; font-family: monospace; font-size: 0.95rem; color: var(--safe); border: 1px solid #334155; line-height: 1.5; }
  .log-container::-webkit-scrollbar { width: 8px; }
  .log-container::-webkit-scrollbar-track { background: #020617; }
  .log-container::-webkit-scrollbar-thumb { background: #334155; border-radius: 4px; }
</style>
</head>
<body>
<div class="dashboard">
  <h1>Security Hub</h1>
  <div id="status-card" class="card status-card status-safe">
    <div class="label">System Status</div>
    <div id="status-text">SAFE</div>
  </div>
  <div class="grid-2">
    <div class="card info-box">
      <span class="label">Detected Target</span>
      <div id="person" class="value">None</div>
    </div>
    <div class="card info-box">
      <span class="label">AI Confidence</span>
      <div id="conf" class="value">0%</div>
    </div>
  </div>
  <div class="card">
    <span class="label" style="text-align:left;">Activity Log</span>
    <div id="log" class="log-container"></div>
  </div>
</div>
<script>
  let lastLog = "";
  setInterval(async () => {
    try {
      let r = await fetch('/data');
      if (!r.ok) return;
      let d = await r.json();
      let statusCard = document.getElementById("status-card");
      let statusText = document.getElementById("status-text");
      statusText.innerText = d.status;
      statusCard.className = "card status-card " + (d.status === "SAFE" ? "status-safe" : "status-alert");
      document.getElementById("person").innerText = d.person;
      document.getElementById("conf").innerText = d.conf + "%";
      let logDiv = document.getElementById("log");
      if (lastLog !== d.log) {
        logDiv.innerHTML = d.log;
        logDiv.scrollTop = logDiv.scrollHeight; 
        lastLog = d.log;
      }
    } catch (error) {}
  }, 500);
</script>
</body>
</html>
)rawliteral";

// ===== WEB ROUTES =====
void handleRoot() { server.send(200, "text/html", page); }
void handleData() {
  String json = "{";
  json += "\"status\":\"" + systemStatus + "\",";
  json += "\"person\":\"" + lastPerson + "\",";
  json += "\"conf\":\"" + confidence + "\",";
  json += "\"log\":\"" + logs + "\"}";
  server.send(200, "application/json", json);
}

// ===== SETUP =====
void setup() {
  Serial.begin(115200);

  pinMode(PIR_PIN, INPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  u8g2.begin();
  u8g2.setBusClock(400000);

  // Start AP & Web Server
  WiFi.softAP(ssid, password);
  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
}

// ===== LOOP =====
void loop() {
  server.handleClient(); // Keep the web server running

  // HOLD CONTROL
  if (hold) {
    if (millis() - holdStart < holdTime) return;
    else hold = false;
  }

  switch (state) {
    case BOOT:
      show("AI Based", "Security System", 5000);
      logs = "Booting sequence initiated...";
      state = WARMUP;
      stateTime = millis();
      break;

    case WARMUP: {
      int sec = (millis() - stateTime) / 1000;
      int remain = 30 - sec;
      show("Initializing", String(remain) + " sec");

      if (sec >= 30) {
        // Wait for clear room before arming
        if (digitalRead(PIR_PIN) == LOW) {
            state = IDLE;
        } else {
            show("Waiting for", "Clear Room...");
        }
      }
      break;
    }

    case IDLE:
      digitalWrite(GREEN_LED, HIGH);
      digitalWrite(RED_LED, LOW);
      systemStatus = "SAFE";
      show("SAFE", "Monitoring...");

      // ONLY read PIR when system is armed
      if (digitalRead(PIR_PIN) == HIGH) {
        delay(50); // Debounce
        if (digitalRead(PIR_PIN) == HIGH) { 
          state = MOTION;
        }
      }
      break;

    case MOTION:
      digitalWrite(GREEN_LED, LOW);
      digitalWrite(RED_LED, HIGH);
      systemStatus = "ALERT";
      logs += "<br>Motion detected! Analyzing...";

      show("MOTION!", "Detected", 3000);
      buzzerBeep();
      Serial.println("MOTION");
      state = CAPTURE;
      break;

    case CAPTURE:
      show("Capturing...", "", 3000);

      if (Serial.available()) {
        String msg = Serial.readStringUntil('\n');
        msg.trim();

        if (msg == "CAPTURED") {
          show("Image", "Captured", 3000);
        }
        else if (msg.startsWith("KNOWN:")) {
          int f = msg.indexOf(':');
          int s = msg.indexOf(':', f + 1);
          name = msg.substring(f + 1, s);
          conf = msg.substring(s + 1);
          isKnown = true;
          
          lastPerson = name;
          confidence = conf;

          state = RESULT;
          stateTime = millis();
        }
        else if (msg == "UNKNOWN") {
          isKnown = false;
          lastPerson = "Unknown";
          confidence = "0";

          state = RESULT;
          stateTime = millis();
        }
      }
      break;

    case RESULT:
      if (isKnown) {
        systemStatus = "SAFE";
        logs += "<br>Welcome, " + name + " (" + conf + "%)";
        show("Hi " + name, conf + "%", 4000);
      } else {
        systemStatus = "ALERT";
        logs += "<br>CRITICAL: Intruder Alert!";
        show("INTRUDER!", "Alert!", 4000);
        buzzerBeep();
      }
      state = RESTART;
      stateTime = millis();
      break;

    case RESTART: {
      int sec = (millis() - stateTime) / 1000;
      int remain = 20 - sec;
      show("Restarting", String(remain) + " sec");

      if (sec >= 20) {
        // Wait for clear room before re-arming
        if (digitalRead(PIR_PIN) == LOW) {
            state = IDLE;
        } else {
            show("Waiting for", "Clear Room...");
        }
      }
      break;
    }
  }
} 
