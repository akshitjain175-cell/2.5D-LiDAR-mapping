/*
  esp8266_rover.ino
  Wi-Fi rover controller for ESP8266 (NodeMCU / Wemos D1 mini) + L298N-style motor driver.

  This ONE sketch replaces both:
    - wave_rover_controller.ino      (Arduino Uno Q firmware)
    - wave_rover_python_main.py      (Uno Q Linux daemon on port 7600)

  It serves the same HTTP commands as before, so the dashboard should keep working:
    Port 7600:  /drive?left=-1..1&right=-1..1   /stop  /ok  /off  /arrow?dir=0..3
                /wiggle  /set_rover_ip  /deviceInfo
    Port 80  :  /cmd?inputA=1&inputB=<left>&inputC=<right>   /stop  /deviceInfo

  No extra libraries needed: ESP8266WiFi and ESP8266WebServer come with the ESP8266 board package.
  There is no LED matrix on an ESP8266, so /ok, /off and /arrow only blink the on-board LED.
*/



// ===================== CHANGE THESE =====================
const char* WIFI_SSID = "YOUR_HOTSPOT_NAME";   // laptop hotspot, 2.4 GHz
const char* WIFI_PASS = "YOUR_HOTSPOT_PASSWORD";
// ========================================================

// ---- Motor driver pins (GPIO numbers; NodeMCU label in brackets) ----
// Left side motors  -> OUT1/OUT2 of the driver
const int PIN_ENA = 5;    // [D1] left speed (PWM)  -> ENA
const int PIN_IN1 = 4;    // [D2] left direction    -> IN1
const int PIN_IN2 = 14;   // [D5] left direction    -> IN2
// Right side motors -> OUT3/OUT4 of the driver
const int PIN_ENB = 12;   // [D6] right speed (PWM) -> ENB
const int PIN_IN3 = 13;   // [D7] right direction   -> IN3
const int PIN_IN4 = 16;   // [D0] right direction   -> IN4

// ---- Tuning ----
const int  MIN_PWM = 350;                 // motors usually do not move below this (0-1023)
const unsigned long WATCHDOG_MS = 1500;   // stop if no command for this long (set 0 to disable)
const int  LED_PIN = LED_BUILTIN;         // on-board LED (LOW = on)

ESP8266WebServer server80(80);
ESP8266WebServer server7600(7600);

unsigned long lastCmdMs = 0;
bool moving = false;

// ---------------------------------------------------------------
void driveSide(int en, int a, int b, float v) {
  v = constrain(v, -1.0f, 1.0f);
  if (fabs(v) < 0.05f) {
    digitalWrite(a, LOW);
    digitalWrite(b, LOW);
    analogWrite(en, 0);
    return;
  }
  digitalWrite(a, v > 0 ? HIGH : LOW);
  digitalWrite(b, v < 0 ? HIGH : LOW);
  analogWrite(en, MIN_PWM + (int)((1023 - MIN_PWM) * fabs(v)));
}

void driveMotors(float left, float right) {
  driveSide(PIN_ENA, PIN_IN1, PIN_IN2, left);
  driveSide(PIN_ENB, PIN_IN3, PIN_IN4, right);
  moving = (fabs(left) >= 0.05f || fabs(right) >= 0.05f);
  lastCmdMs = millis();
}

void stopMotors() {
  driveMotors(0, 0);
  moving = false;
}

void blinkLed() {
  digitalWrite(LED_PIN, LOW);
  delay(40);
  digitalWrite(LED_PIN, HIGH);
}

// ---------------------------------------------------------------
void sendJson(ESP8266WebServer &s, const String &body) {
  s.sendHeader("Access-Control-Allow-Origin", "*");   // lets the dashboard on localhost call us
  s.send(200, "application/json", body);
}

void registerRoutes(ESP8266WebServer &s) {
  // Used by the Python daemon API (port 7600)
  s.on("/drive", [&s]() {
    float l = s.arg("left").toFloat();
    float r = s.arg("right").toFloat();
    driveMotors(l, r);
    sendJson(s, "{\"status\":\"ok\",\"left\":" + String(l, 2) + ",\"right\":" + String(r, 2) + "}");
  });

  // Used by the native Waveshare-style API (port 80): /cmd?inputA=1&inputB=L&inputC=R
  s.on("/cmd", [&s]() {
    if (s.arg("inputA").toInt() == 1) {
      driveMotors(s.arg("inputB").toFloat(), s.arg("inputC").toFloat());
    }
    sendJson(s, "{\"status\":\"ok\"}");
  });

  s.on("/stop", [&s]() {
    stopMotors();
    sendJson(s, "{\"status\":\"ok\",\"action\":\"stop\"}");
  });

  s.on("/ok", [&s]() {
    blinkLed();
    sendJson(s, "{\"status\":\"ok\",\"matrix\":\"ok\"}");
  });

  s.on("/off", [&s]() {
    blinkLed();
    sendJson(s, "{\"status\":\"ok\",\"matrix\":\"off\"}");
  });

  s.on("/arrow", [&s]() {
    blinkLed();
    sendJson(s, "{\"status\":\"ok\",\"dir\":" + String(s.arg("dir").toInt()) + "}");
  });

  // Quick "wiggle" to prove the wheels respond (blocks the server ~0.8 s)
  s.on("/wiggle", [&s]() {
    driveMotors(-0.85f, 0.85f); delay(350);
    driveMotors(0.85f, -0.85f); delay(350);
    stopMotors();
    sendJson(s, "{\"status\":\"ok\",\"action\":\"wiggle_started\"}");
  });

  s.on("/set_rover_ip", [&s]() {
    sendJson(s, "{\"status\":\"ok\",\"rover_ip\":\"" + WiFi.localIP().toString() + "\"}");
  });

  s.on("/deviceInfo", [&s]() {
    // No battery sensing on a bare ESP8266 board, so V is 0
    sendJson(s, "{\"V\":0.0,\"status\":\"esp8266_online\",\"ip\":\"" + WiFi.localIP().toString() + "\"}");
  });

  s.onNotFound([&s]() {
    sendJson(s, "{\"status\":\"ok\",\"service\":\"esp8266_rover\",\"rover_ip\":\"" + WiFi.localIP().toString() + "\"}");
  });
}

// ---------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(PIN_ENA, OUTPUT); pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_ENB, OUTPUT); pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);
  stopMotors();

  WiFi.mode(WIFI_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);   // lower latency
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Connected. ROVER IP: ");
  Serial.println(WiFi.localIP());      // <-- type this IP into the dashboard
  blinkLed();

  registerRoutes(server80);
  registerRoutes(server7600);
  server80.begin();
  server7600.begin();
  Serial.println("HTTP servers ready on ports 80 and 7600");
}

void loop() {
  server80.handleClient();
  server7600.handleClient();

  // Safety: stop if commands stop arriving (Wi-Fi drop, laptop closed, etc.)
  if (WATCHDOG_MS > 0 && moving && millis() - lastCmdMs > WATCHDOG_MS) {
    stopMotors();
  }
}
