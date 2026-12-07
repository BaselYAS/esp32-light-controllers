#include <Arduino.h>
#include <ETH.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WebServer.h>
#include "config.h"

// Preferences storage
Preferences preferences;

// Configuration struct
struct Config {
  char mqtt_server[40] = MQTT_SERVER;
  int mqtt_port = MQTT_PORT;
  char mqtt_user[32] = MQTT_USERNAME;
  char mqtt_pass[32] = MQTT_PASSWORD;
  char device_id[32] = MQTT_CLIENT_ID;
  int pwm_frequency = PWM_FREQUENCY;
} config;

// Global objects
WiFiClient ethClient;
PubSubClient mqtt(ethClient);
WebServer server(WEB_SERVER_PORT);

// Light state
bool lightOn = false;
uint8_t brightness = 255;
uint8_t red = 255;
uint8_t green = 255;
uint8_t blue = 255;
uint8_t white = 255;

// MQTT Topics
String TOPIC_STATE;
String TOPIC_SET;
String TOPIC_BRIGHTNESS;
String TOPIC_BRIGHTNESS_SET;
String TOPIC_RGB;
String TOPIC_RGB_SET;
String TOPIC_WHITE;
String TOPIC_WHITE_SET;

// Forward declarations
void updateLight();
void publishState();
void connectMQTT();
void mqttCallback(char* topic, byte* payload, unsigned int length);
void onEthEvent(WiFiEvent_t event);
void loadConfig();
void saveConfig();
void setupWebServer();
void buildTopics();
void handleRoot();
void handleSave();
void handleRestart();
void handleControl();
void handleApiPower();
void handleApiBrightness();
void handleApiColor();
void handleApiWhite();

// Build MQTT topics
void buildTopics() {
  String base = "home/" + String(config.device_id);
  TOPIC_STATE = base + "/state";
  TOPIC_SET = base + "/set";
  TOPIC_BRIGHTNESS = base + "/brightness";
  TOPIC_BRIGHTNESS_SET = base + "/brightness/set";
  TOPIC_RGB = base + "/rgb";
  TOPIC_RGB_SET = base + "/rgb/set";
  TOPIC_WHITE = base + "/white";
  TOPIC_WHITE_SET = base + "/white/set";
}

// Load config
void loadConfig() {
  preferences.begin("rgbw-config", false);
  preferences.getString("mqtt_server", config.mqtt_server, sizeof(config.mqtt_server));
  config.mqtt_port = preferences.getInt("mqtt_port", MQTT_PORT);
  preferences.getString("mqtt_user", config.mqtt_user, sizeof(config.mqtt_user));
  preferences.getString("mqtt_pass", config.mqtt_pass, sizeof(config.mqtt_pass));
  preferences.getString("device_id", config.device_id, sizeof(config.device_id));
  config.pwm_frequency = preferences.getInt("pwm_freq", PWM_FREQUENCY);
  preferences.end();
  
  Serial.println("Config loaded:");
  Serial.print("  Server: "); Serial.println(config.mqtt_server);
  Serial.print("  Device: "); Serial.println(config.device_id);
  buildTopics();
}

// Save config
void saveConfig() {
  preferences.begin("rgbw-config", false);
  preferences.putString("mqtt_server", config.mqtt_server);
  preferences.putInt("mqtt_port", config.mqtt_port);
  preferences.putString("mqtt_user", config.mqtt_user);
  preferences.putString("mqtt_pass", config.mqtt_pass);
  preferences.putString("device_id", config.device_id);
  preferences.putInt("pwm_freq", config.pwm_frequency);
  preferences.end();
  Serial.println("Config saved!");
  buildTopics();
}

// Ethernet events
void onEthEvent(WiFiEvent_t event) {
  switch (event) {
    case ARDUINO_EVENT_ETH_GOT_IP:
      Serial.print("IP: ");
      Serial.println(ETH.localIP());
      Serial.print("Web: http://");
      Serial.println(ETH.localIP());
      break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      Serial.println("ETH disconnected");
      break;
    default:
      break;
  }
}

// MQTT callback
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  
  Serial.print("MQTT: "); Serial.print(topic); Serial.print(" = "); Serial.println(message);
  
  if (String(topic) == TOPIC_SET) {
    lightOn = (message == "ON");
    updateLight();
    publishState();
  }
  
  if (String(topic) == TOPIC_BRIGHTNESS_SET) {
    brightness = constrain(message.toInt(), 0, 255);
    if (brightness > 0 && !lightOn) lightOn = true;
    updateLight();
    publishState();
  }
  
  if (String(topic) == TOPIC_RGB_SET) {
    // Parse RGB format: "255,128,64"
    int firstComma = message.indexOf(',');
    int secondComma = message.indexOf(',', firstComma + 1);
    
    if (firstComma > 0 && secondComma > 0) {
      red = constrain(message.substring(0, firstComma).toInt(), 0, 255);
      green = constrain(message.substring(firstComma + 1, secondComma).toInt(), 0, 255);
      blue = constrain(message.substring(secondComma + 1).toInt(), 0, 255);
      updateLight();
      publishState();
    }
  }
  
  if (String(topic) == TOPIC_WHITE_SET) {
    white = constrain(message.toInt(), 0, 255);
    updateLight();
    publishState();
  }
}

// Update light
void updateLight() {
  if (!lightOn || brightness == 0) {
    // All channels off
    ledcWrite(RED_PWM_CHANNEL, 0);
    ledcWrite(GREEN_PWM_CHANNEL, 0);
    ledcWrite(BLUE_PWM_CHANNEL, 0);
    ledcWrite(WHITE_PWM_CHANNEL, 0);
    
    Serial.println("Light: OFF - All channels 0");
    return;
  }
  
  // Calculate PWM values with brightness scaling
  int redPWM = (red * brightness) / 255;
  int greenPWM = (green * brightness) / 255;
  int bluePWM = (blue * brightness) / 255;
  int whitePWM = (white * brightness) / 255;
  
  ledcWrite(RED_PWM_CHANNEL, redPWM);
  ledcWrite(GREEN_PWM_CHANNEL, greenPWM);
  ledcWrite(BLUE_PWM_CHANNEL, bluePWM);
  ledcWrite(WHITE_PWM_CHANNEL, whitePWM);
  
  Serial.print("Light: ON | Brightness: "); Serial.print(brightness);
  Serial.print(" | R:"); Serial.print(redPWM);
  Serial.print(" G:"); Serial.print(greenPWM);
  Serial.print(" B:"); Serial.print(bluePWM);
  Serial.print(" W:"); Serial.println(whitePWM);
}

// Publish state
void publishState() {
  mqtt.publish(TOPIC_STATE.c_str(), lightOn ? "ON" : "OFF", true);
  mqtt.publish(TOPIC_BRIGHTNESS.c_str(), String(brightness).c_str(), true);
  
  String rgbValue = String(red) + "," + String(green) + "," + String(blue);
  mqtt.publish(TOPIC_RGB.c_str(), rgbValue.c_str(), true);
  mqtt.publish(TOPIC_WHITE.c_str(), String(white).c_str(), true);
}

// Connect MQTT (non-blocking)
void connectMQTT() {
  static unsigned long lastAttempt = 0;
  
  if (!ETH.linkUp()) return;
  
  if (!mqtt.connected() && (millis() - lastAttempt > 5000)) {
    lastAttempt = millis();
    Serial.print("MQTT...");
    
    if (mqtt.connect(config.device_id, config.mqtt_user, config.mqtt_pass)) {
      Serial.println("OK");
      mqtt.subscribe(TOPIC_SET.c_str());
      mqtt.subscribe(TOPIC_BRIGHTNESS_SET.c_str());
      mqtt.subscribe(TOPIC_RGB_SET.c_str());
      mqtt.subscribe(TOPIC_WHITE_SET.c_str());
      publishState();
    } else {
      Serial.println("fail");
    }
  }
}

// Web handlers
void handleRoot() {
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>RGBW Light</title>";
  html += "<style>*{margin:0;padding:0;box-sizing:border-box}body{font-family:system-ui,sans-serif;background:linear-gradient(135deg,#667eea 0%,#764ba2 100%);min-height:100vh;padding:20px;display:flex;align-items:center;justify-content:center}";
  html += ".c{background:#fff;border-radius:16px;box-shadow:0 20px 60px rgba(0,0,0,.3);max-width:500px;width:100%;padding:40px}h1{color:#333;margin-bottom:10px;font-size:28px}.s{color:#666;margin-bottom:30px;font-size:14px}";
  html += ".g{margin-bottom:20px}label{display:block;color:#555;font-weight:600;margin-bottom:8px;font-size:14px}input{width:100%;padding:12px;border:2px solid #e0e0e0;border-radius:8px;font-size:15px}";
  html += "input:focus{outline:none;border-color:#667eea}.btn{width:100%;padding:14px;background:linear-gradient(135deg,#667eea 0%,#764ba2 100%);color:#fff;border:none;border-radius:8px;font-size:16px;font-weight:600;cursor:pointer;margin-top:10px}";
  html += ".btn:hover{transform:translateY(-2px)}.btn2{background:#6c757d}.i{background:#e7f3ff;border-left:4px solid #2196F3;padding:15px;margin-bottom:25px;border-radius:4px;font-size:13px;color:#0d47a1}";
  html += ".yaml{background:#f8f9fa;border:1px solid #dee2e6;border-radius:8px;padding:20px;margin:25px 0;font-family:monospace;font-size:12px;white-space:pre-wrap;word-wrap:break-word;position:relative}";
  html += ".yaml-title{font-family:system-ui;font-weight:600;color:#333;margin-bottom:10px;font-size:14px}.copy-btn{position:absolute;top:10px;right:10px;padding:6px 12px;background:#667eea;color:#fff;border:none;border-radius:4px;cursor:pointer;font-size:11px}";
  html += ".copy-btn:hover{background:#5568d3}</style></head>";
  html += "<body><div class='c'><h1>🌈 RGBW Light</h1><p class='s'>Four Channel Config</p><div class='i'><b>IP:</b> " + ETH.localIP().toString() + "<br><b>ID:</b> " + String(config.device_id);
  html += "<br><b>R:</b> GPIO" + String(RED_PWM_PIN) + " | <b>G:</b> GPIO" + String(GREEN_PWM_PIN);
  html += "<br><b>B:</b> GPIO" + String(BLUE_PWM_PIN) + " | <b>W:</b> GPIO" + String(WHITE_PWM_PIN);
  html += "<br><br><a href='/control' style='color:#2196F3;text-decoration:none;font-weight:600'>🎨 Open Control Panel →</a></div>";
  
  // Home Assistant YAML
  html += "<div class='yaml-title'>📋 Home Assistant Config (configuration.yaml)</div>";
  html += "<div class='yaml'><button class='copy-btn' onclick='copyYaml()'>Copy</button>";
  html += "mqtt:\n";
  html += "  light:\n";
  html += "    - name: \"" + String(config.device_id) + "\"\n";
  html += "      unique_id: \"" + String(config.device_id) + "_001\"\n";
  html += "      state_topic: \"" + TOPIC_STATE + "\"\n";
  html += "      command_topic: \"" + TOPIC_SET + "\"\n";
  html += "      brightness_state_topic: \"" + TOPIC_BRIGHTNESS + "\"\n";
  html += "      brightness_command_topic: \"" + TOPIC_BRIGHTNESS_SET + "\"\n";
  html += "      rgb_state_topic: \"" + TOPIC_RGB + "\"\n";
  html += "      rgb_command_topic: \"" + TOPIC_RGB_SET + "\"\n";
  html += "      white_state_topic: \"" + TOPIC_WHITE + "\"\n";
  html += "      white_command_topic: \"" + TOPIC_WHITE_SET + "\"\n";
  html += "      brightness_scale: 255\n";
  html += "      white_scale: 255\n";
  html += "      optimistic: false\n";
  html += "      qos: 1\n";
  html += "      payload_on: \"ON\"\n";
  html += "      payload_off: \"OFF\"";
  html += "</div>";
  
  html += "<form method='POST' action='/save'><div class='g'><label>MQTT Server</label><input name='mqtt_server' value='" + String(config.mqtt_server) + "'></div>";
  html += "<div class='g'><label>Port</label><input type='number' name='mqtt_port' value='" + String(config.mqtt_port) + "'></div>";
  html += "<div class='g'><label>User</label><input name='mqtt_user' value='" + String(config.mqtt_user) + "'></div>";
  html += "<div class='g'><label>Pass</label><input type='password' name='mqtt_pass' value='" + String(config.mqtt_pass) + "'></div>";
  html += "<div class='g'><label>Device ID</label><input name='device_id' value='" + String(config.device_id) + "'></div>";
  html += "<div class='g'><label>PWM Freq (Hz)</label><input type='number' name='pwm_freq' value='" + String(config.pwm_frequency) + "' min='100' max='20000'></div>";
  html += "<button type='submit' class='btn'>💾 Save & Restart</button>";
  html += "<button type='button' class='btn btn2' onclick=\"location.href='/restart'\">🔄 Restart</button></form>";
  html += "<script>function copyYaml(){const t=document.querySelector('.yaml').innerText;const tmp=document.createElement('textarea');tmp.value=t;document.body.appendChild(tmp);tmp.select();document.execCommand('copy');document.body.removeChild(tmp);alert('Copied!')}</script>";
  html += "</div></body></html>";
  server.send(200, "text/html", html);
}

void handleSave() {
  if (server.hasArg("mqtt_server")) server.arg("mqtt_server").toCharArray(config.mqtt_server, sizeof(config.mqtt_server));
  if (server.hasArg("mqtt_port")) config.mqtt_port = server.arg("mqtt_port").toInt();
  if (server.hasArg("mqtt_user")) server.arg("mqtt_user").toCharArray(config.mqtt_user, sizeof(config.mqtt_user));
  if (server.hasArg("mqtt_pass")) server.arg("mqtt_pass").toCharArray(config.mqtt_pass, sizeof(config.mqtt_pass));
  if (server.hasArg("device_id")) server.arg("device_id").toCharArray(config.device_id, sizeof(config.device_id));
  if (server.hasArg("pwm_freq")) config.pwm_frequency = server.arg("pwm_freq").toInt();
  
  saveConfig();
  server.send(200, "text/html", "<h2>Saved! Restarting...</h2><script>setTimeout(()=>location.href='/',3000)</script>");
  delay(1000);
  ESP.restart();
}

void handleRestart() {
  server.send(200, "text/html", "<h2>Restarting...</h2><script>setTimeout(()=>location.href='/',10000)</script>");
  delay(1000);
  ESP.restart();
}

void handleControl() {
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>RGBW Control</title>";
  html += "<style>*{margin:0;padding:0;box-sizing:border-box}body{font-family:system-ui,sans-serif;background:linear-gradient(135deg,#667eea 0%,#764ba2 100%);min-height:100vh;padding:20px}";
  html += ".container{max-width:600px;margin:0 auto;background:#fff;border-radius:16px;padding:30px;box-shadow:0 20px 60px rgba(0,0,0,.3)}";
  html += "h1{color:#333;margin-bottom:20px;font-size:24px}";
  html += ".control-group{margin-bottom:25px}label{display:block;color:#555;font-weight:600;margin-bottom:10px;font-size:14px}";
  html += "input[type=range]{width:100%;height:8px;border-radius:4px;background:#e0e0e0;outline:none;-webkit-appearance:none}";
  html += "input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;appearance:none;width:20px;height:20px;border-radius:50%;background:#667eea;cursor:pointer}";
  html += "input[type=range]::-moz-range-thumb{width:20px;height:20px;border-radius:50%;background:#667eea;cursor:pointer;border:none}";
  html += ".value-display{display:inline-block;min-width:50px;padding:4px 12px;background:#f0f0f0;border-radius:4px;margin-left:10px;font-size:14px;font-weight:600}";
  html += ".color-preview{width:100%;height:80px;border-radius:8px;margin-top:10px;border:2px solid #e0e0e0}";
  html += ".btn-group{display:flex;gap:10px;margin-top:20px}.btn{flex:1;padding:14px;border:none;border-radius:8px;font-size:16px;font-weight:600;cursor:pointer}";
  html += ".btn-on{background:#10b981;color:#fff}.btn-off{background:#ef4444;color:#fff}.btn-back{background:#6c757d;color:#fff}";
  html += ".btn:hover{transform:translateY(-2px);transition:transform .2s}";
  html += ".status{padding:15px;background:#e7f3ff;border-left:4px solid #2196F3;border-radius:4px;margin-bottom:20px;font-size:13px;color:#0d47a1}";
  html += "</style></head><body><div class='container'>";
  html += "<h1>🎨 RGBW Control Panel</h1>";
  html += "<div class='status'><b>Mode:</b> Local Control (No MQTT)<br><b>Status:</b> " + String(lightOn ? "ON" : "OFF") + "</div>";
  
  // Power buttons
  html += "<div class='btn-group'>";
  html += "<button class='btn btn-on' onclick='setPower(true)'>💡 Turn ON</button>";
  html += "<button class='btn btn-off' onclick='setPower(false)'>⚫ Turn OFF</button>";
  html += "</div>";
  
  // Brightness
  html += "<div class='control-group'><label>Brightness <span class='value-display' id='bri-val'>" + String(brightness) + "</span></label>";
  html += "<input type='range' min='0' max='255' value='" + String(brightness) + "' oninput='updateBrightness(this.value)'></div>";
  
  // RGB sliders
  html += "<div class='control-group'><label>RGB Colors</label>";
  html += "<div style='display:flex;gap:10px;margin-bottom:10px'>";
  html += "<div style='flex:1'><label style='font-size:12px'>R <span class='value-display' id='r-val'>" + String(red) + "</span></label>";
  html += "<input type='range' min='0' max='255' value='" + String(red) + "' oninput='updateColor()' id='r-slider'></div>";
  html += "<div style='flex:1'><label style='font-size:12px'>G <span class='value-display' id='g-val'>" + String(green) + "</span></label>";
  html += "<input type='range' min='0' max='255' value='" + String(green) + "' oninput='updateColor()' id='g-slider'></div>";
  html += "<div style='flex:1'><label style='font-size:12px'>B <span class='value-display' id='b-val'>" + String(blue) + "</span></label>";
  html += "<input type='range' min='0' max='255' value='" + String(blue) + "' oninput='updateColor()' id='b-slider'></div>";
  html += "</div></div>";
  
  // White slider
  html += "<div class='control-group'><label>White <span class='value-display' id='w-val'>" + String(white) + "</span></label>";
  html += "<input type='range' min='0' max='255' value='" + String(white) + "' oninput='updateWhite(this.value)' id='w-slider'></div>";
  
  // Color preview
  html += "<div class='color-preview' id='preview'></div>";
  
  // Back button
  html += "<button class='btn btn-back' onclick=\"location.href='/'\">← Back</button>";
  html += "</div>";
  
  // JavaScript
  html += "<script>";
  html += "function updatePreview(){const r=document.getElementById('r-slider').value;";
  html += "const g=document.getElementById('g-slider').value;";
  html += "const b=document.getElementById('b-slider').value;";
  html += "document.getElementById('preview').style.background='rgb('+r+','+g+','+b+')';}";
  html += "updatePreview();";
  html += "function setPower(on){fetch('/api/power?state='+(on?'on':'off')).then(()=>setTimeout(()=>location.reload(),500));}";
  html += "function updateBrightness(v){document.getElementById('bri-val').textContent=v;fetch('/api/brightness?value='+v);}";
  html += "function updateColor(){const r=document.getElementById('r-slider').value;";
  html += "const g=document.getElementById('g-slider').value;";
  html += "const b=document.getElementById('b-slider').value;";
  html += "document.getElementById('r-val').textContent=r;document.getElementById('g-val').textContent=g;document.getElementById('b-val').textContent=b;";
  html += "updatePreview();fetch('/api/color?r='+r+'&g='+g+'&b='+b);}";
  html += "function updateWhite(v){document.getElementById('w-val').textContent=v;fetch('/api/white?value='+v);}";
  html += "</script></body></html>";
  
  server.send(200, "text/html", html);
}

void handleApiPower() {
  if (server.hasArg("state")) {
    lightOn = (server.arg("state") == "on");
    updateLight();
    server.send(200, "text/plain", "OK");
  }
}

void handleApiBrightness() {
  if (server.hasArg("value")) {
    brightness = constrain(server.arg("value").toInt(), 0, 255);
    updateLight();
    server.send(200, "text/plain", "OK");
  }
}

void handleApiColor() {
  if (server.hasArg("r") && server.hasArg("g") && server.hasArg("b")) {
    red = constrain(server.arg("r").toInt(), 0, 255);
    green = constrain(server.arg("g").toInt(), 0, 255);
    blue = constrain(server.arg("b").toInt(), 0, 255);
    updateLight();
    server.send(200, "text/plain", "OK");
  }
}

void handleApiWhite() {
  if (server.hasArg("value")) {
    white = constrain(server.arg("value").toInt(), 0, 255);
    updateLight();
    server.send(200, "text/plain", "OK");
  }
}

void setupWebServer() {
  server.on("/", handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/restart", handleRestart);
  server.on("/control", handleControl);
  server.on("/api/power", handleApiPower);
  server.on("/api/brightness", handleApiBrightness);
  server.on("/api/color", handleApiColor);
  server.on("/api/white", handleApiWhite);
  server.begin();
  Serial.println("Web server started");
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n=== RGBW Light Controller ===");
  
  loadConfig();
  
  // Setup PWM for all 4 channels
  ledcSetup(RED_PWM_CHANNEL, config.pwm_frequency, PWM_RESOLUTION);
  ledcSetup(GREEN_PWM_CHANNEL, config.pwm_frequency, PWM_RESOLUTION);
  ledcSetup(BLUE_PWM_CHANNEL, config.pwm_frequency, PWM_RESOLUTION);
  ledcSetup(WHITE_PWM_CHANNEL, config.pwm_frequency, PWM_RESOLUTION);
  
  ledcAttachPin(RED_PWM_PIN, RED_PWM_CHANNEL);
  ledcAttachPin(GREEN_PWM_PIN, GREEN_PWM_CHANNEL);
  ledcAttachPin(BLUE_PWM_PIN, BLUE_PWM_CHANNEL);
  ledcAttachPin(WHITE_PWM_PIN, WHITE_PWM_CHANNEL);
  
  // Start with all off
  ledcWrite(RED_PWM_CHANNEL, 0);
  ledcWrite(GREEN_PWM_CHANNEL, 0);
  ledcWrite(BLUE_PWM_CHANNEL, 0);
  ledcWrite(WHITE_PWM_CHANNEL, 0);
  
  Serial.println("PWM initialized:");
  Serial.print("  R: GPIO"); Serial.print(RED_PWM_PIN); Serial.print(" (CH"); Serial.print(RED_PWM_CHANNEL); Serial.println(")");
  Serial.print("  G: GPIO"); Serial.print(GREEN_PWM_PIN); Serial.print(" (CH"); Serial.print(GREEN_PWM_CHANNEL); Serial.println(")");
  Serial.print("  B: GPIO"); Serial.print(BLUE_PWM_PIN); Serial.print(" (CH"); Serial.print(BLUE_PWM_CHANNEL); Serial.println(")");
  Serial.print("  W: GPIO"); Serial.print(WHITE_PWM_PIN); Serial.print(" (CH"); Serial.print(WHITE_PWM_CHANNEL); Serial.println(")");
  
  // Setup Ethernet
  WiFi.onEvent(onEthEvent);
  ETH.begin(ETH_PHY_ADDR, ETH_PHY_POWER, ETH_PHY_MDC, ETH_PHY_MDIO, ETH_PHY_TYPE, ETH_CLK_MODE);
  
  Serial.print("Waiting ETH");
  while (!ETH.linkUp()) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("OK!");
  
  setupWebServer();
  
  mqtt.setServer(config.mqtt_server, config.mqtt_port);
  mqtt.setCallback(mqttCallback);
  
  Serial.println("Ready!");
}

void loop() {
  server.handleClient();
  
  // Auto-reconnect MQTT
  connectMQTT();
  
  // Process MQTT if connected
  if (mqtt.connected()) {
    mqtt.loop();
  }
  
  // Update light only when state changes (non-blocking)
  static bool lastLightOn = false;
  static uint8_t lastBrightness = 0;
  static uint8_t lastRed = 0, lastGreen = 0, lastBlue = 0, lastWhite = 0;
  
  if (lightOn != lastLightOn || brightness != lastBrightness || 
      red != lastRed || green != lastGreen || blue != lastBlue || white != lastWhite) {
    updateLight();
    lastLightOn = lightOn;
    lastBrightness = brightness;
    lastRed = red;
    lastGreen = green;
    lastBlue = blue;
    lastWhite = white;
  }
}