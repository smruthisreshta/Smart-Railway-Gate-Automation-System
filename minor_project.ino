#include <WiFi.h>
#include <WebServer.h>

// ===== CONFIGURATION =====
#define WIFI_SSID     "SHRIYA"
#define WIFI_PASSWORD "SHRIY*1985"

#define AP_SSID       "ESP32_Gate_AP"
#define AP_PASSWORD   "12345678"

#define IR_PIN        4
#define OPEN_LED_PIN  12  // Green LED
#define CLOSE_LED_PIN 14  // Red LED

#define CLOSE_DURATION 8   // seconds gate stays closed
#define APPROACH_TIME  5   // seconds after train detected

// ===== GLOBAL STATE =====
bool approaching = false;
bool gateClosed = false;

unsigned long approachStartMillis = 0;
unsigned long closeStartMillis = 0;

int countdownApproach = 0;
int countdownGate = 0;

WebServer server(80);

// ===== EMBEDDED HTML DASHBOARD =====
const char MAIN_PAGE[] PROGMEM = R"====(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<title>Smart Railway Gate Dashboard</title>
<style>
  body { 
    font-family: Arial; 
    text-align:center; 
    padding:20px; 
    background:#eef1f5; 
  }

  h1 { color:#333; }

  .status-box {
    margin:20px auto;
    padding:10px;
    width:260px;
    border-radius:12px;
    font-size:28px;
    color:white;
  }

  .countdown {
    font-size:48px;
    margin:10px;
    color:#333;
  }

  /* Gate Animation */
  .gate-container {
    position:relative;
    width:210px;
    height:150px;
    margin:40px auto;
    background:#ddd;
    border-radius:10px;
    border:3px solid #bbb;
  }

  .barrier {
    width:160px;
    height:10px;
    background:red;
    position:absolute;
    bottom:40px;
    left:20px;
    transform-origin:left center;
    transition:transform 0.8s ease-in-out;
  }

  .bar-open { transform:rotate(-70deg); }
  .bar-closed { transform:rotate(0deg); }

</style>
</head>
<body>

<h1>🚦 Smart Railway Gate</h1>

<div id="statusBox" class="status-box">Loading...</div>
<div id="countdown" class="countdown">0</div>

<div class="gate-container">
  <div id="gateBarrier" class="barrier bar-open"></div>
</div>

<script>
function updateStatus() {
  fetch("/status")
    .then(res => res.json())
    .then(data => {

      let box = document.getElementById("statusBox");
      let barrier = document.getElementById("gateBarrier");

      box.textContent = "Gate " + data.phase;
      document.getElementById("countdown").textContent = data.countdown;

      // Color themes & animation
      if(data.phase === "Open") {
        box.style.background = "#2ecc71";   // green
        barrier.className = "barrier bar-open";
      }
      else if(data.phase === "Closed") {
        box.style.background = "#e74c3c";   // red
        barrier.className = "barrier bar-closed";
      }
      else if(data.phase === "Approaching") {
        box.style.background = "#f1c40f";   // yellow
        barrier.className = "barrier bar-closed";
      }
    });
}

setInterval(updateStatus, 300);
</script>

</body>
</html>
)====";

// ===== SETUP =====
void setup() {
  Serial.begin(115200);

  pinMode(IR_PIN, INPUT);
  pinMode(OPEN_LED_PIN, OUTPUT);
  pinMode(CLOSE_LED_PIN, OUTPUT);

  digitalWrite(OPEN_LED_PIN, HIGH); // start open
  digitalWrite(CLOSE_LED_PIN, LOW);

  // Try connecting to WiFi
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi...");
  int tries = 0;

  while (WiFi.status() != WL_CONNECTED && tries < 20) {
    delay(500);
    Serial.print(".");
    tries++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected to WiFi!");
    Serial.print("ESP32 IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWiFi failed. Starting Access Point...");
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    Serial.println("Connect to: ESP32_Gate_AP");
    Serial.println("Open: http://192.168.4.1/");
  }

  // Serve the webpage
  server.on("/", []() {
    server.send(200, "text/html", MAIN_PAGE);
  });

  // Serve JSON status data
  server.on("/status", []() {
    String phase;
    int cd = 0;

    if (approaching) {
      phase = "Approaching";
      cd = countdownApproach;
    } else if (gateClosed) {
      phase = "Closed";
      cd = countdownGate;
    } else {
      phase = "Open";
      cd = 0;
    }

    String json = "{\"phase\":\"" + phase + "\",\"countdown\":" + cd + "}";

    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.send(200, "application/json", json);
  });

  server.begin();
  Serial.println("Web server started!");
}

// ===== MAIN LOOP =====
void loop() {
  server.handleClient();

  int sensorVal = digitalRead(IR_PIN);

  // Train detected
  if (sensorVal == LOW && !approaching && !gateClosed) {
    approaching = true;
    approachStartMillis = millis();
    countdownApproach = APPROACH_TIME;
    Serial.println("Train detected → Approaching...");
  }

  // Approaching countdown
  if (approaching) {
    unsigned long elapsed = (millis() - approachStartMillis) / 1000;
    countdownApproach = APPROACH_TIME - elapsed;

    if (countdownApproach < 0) countdownApproach = 0;

    if (elapsed >= APPROACH_TIME) {
      Serial.println("Closing gate...");

      digitalWrite(OPEN_LED_PIN, LOW);
      digitalWrite(CLOSE_LED_PIN, HIGH);

      gateClosed = true;
      closeStartMillis = millis();
      countdownGate = CLOSE_DURATION;
      approaching = false;
    }
  }

  // Gate closed countdown
  if (gateClosed) {
    unsigned long elapsed = (millis() - closeStartMillis) / 1000;
    countdownGate = CLOSE_DURATION - elapsed;

    if (countdownGate <= 0) {
      Serial.println("Opening gate...");

      digitalWrite(OPEN_LED_PIN, HIGH);
      digitalWrite(CLOSE_LED_PIN, LOW);

      gateClosed = false;
    }
  }

  delay(40);
}