#include <Arduino.h>
#include <ETH.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WebServer.h>
#include <FastLED.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"

// OLED Display settings
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C
#define OLED_SDA 13
#define OLED_SCL 16

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// Preferences storage
Preferences preferences;

// Configuration struct
struct Config {
  char mqtt_server[40] = "192.168.1.10";
  int mqtt_port = 1883;
  char mqtt_user[32] = "YOUR_MQTT_USER";
  char mqtt_pass[32] = "YOUR_MQTT_PASSWORD";
  char device_id[32] = "rgblight";
  int num_leds = 300;
  int color_order = 0;  // 0=GRB, 1=RGB, 2=BRG, 3=BGR, 4=RBG, 5=GBR
} config;

// Global objects
WiFiClient ethClient;
PubSubClient mqtt(ethClient);
WebServer server(WEB_SERVER_PORT);

// LED array pointer
CRGB* leds = nullptr;

// Light state
bool lightOn = false;
uint8_t brightness = 255;
uint8_t red = 255;
uint8_t green = 255;
uint8_t blue = 255;
String currentEffect = "solid";
uint8_t effectSpeed = 128;  // 0-255

// MQTT Topics
String TOPIC_STATE;
String TOPIC_SET;
String TOPIC_BRIGHTNESS;
String TOPIC_BRIGHTNESS_SET;
String TOPIC_RGB;
String TOPIC_RGB_SET;
String TOPIC_EFFECT;
String TOPIC_EFFECT_SET;

// Display update timing
unsigned long lastDisplayUpdate = 0;
const unsigned long DISPLAY_INTERVAL = 5000;  // 5 seconds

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
void handleApiEffect();
void updateDisplay();
void reconnectEthernet();

// Build MQTT topics
void buildTopics() {
  TOPIC_STATE = "home/" + String(config.device_id) + "/state";
  TOPIC_SET = "home/" + String(config.device_id) + "/set";
  TOPIC_BRIGHTNESS = "home/" + String(config.device_id) + "/brightness";
  TOPIC_BRIGHTNESS_SET = "home/" + String(config.device_id) + "/brightness/set";
  TOPIC_RGB = "home/" + String(config.device_id) + "/rgb";
  TOPIC_RGB_SET = "home/" + String(config.device_id) + "/rgb/set";
  TOPIC_EFFECT = "home/" + String(config.device_id) + "/effect";
  TOPIC_EFFECT_SET = "home/" + String(config.device_id) + "/effect/set";
}

// Load config
void loadConfig() {
  preferences.begin("rgb-config", false);
  preferences.getString("mqtt_server", config.mqtt_server, sizeof(config.mqtt_server));
  config.mqtt_port = preferences.getInt("mqtt_port", 1883);
  preferences.getString("mqtt_user", config.mqtt_user, sizeof(config.mqtt_user));
  preferences.getString("mqtt_pass", config.mqtt_pass, sizeof(config.mqtt_pass));
  preferences.getString("device_id", config.device_id, sizeof(config.device_id));
  config.num_leds = preferences.getInt("num_leds", 300);
  config.color_order = preferences.getInt("color_order", 0);
  preferences.end();
  
  Serial.println("Config loaded:");
  Serial.print("  Server: "); Serial.println(config.mqtt_server);
  Serial.print("  Device: "); Serial.println(config.device_id);
  Serial.print("  Num LEDs: "); Serial.println(config.num_leds);
  Serial.print("  Color Order: "); Serial.println(config.color_order);
  buildTopics();
}

// Save config
void saveConfig() {
  preferences.begin("rgb-config", false);
  preferences.putString("mqtt_server", config.mqtt_server);
  preferences.putInt("mqtt_port", config.mqtt_port);
  preferences.putString("mqtt_user", config.mqtt_user);
  preferences.putString("mqtt_pass", config.mqtt_pass);
  preferences.putString("device_id", config.device_id);
  preferences.putInt("num_leds", config.num_leds);
  preferences.putInt("color_order", config.color_order);
  preferences.end();
  Serial.println("Config saved!");
  buildTopics();
}

// Update OLED Display
void updateDisplay() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  
  // Line 1: IP address (last octet only, no label)
  display.setCursor(0, 0);
  if (ETH.linkUp()) {
    display.println(ETH.localIP().toString());
  } else {
    display.println("No ETH");
  }
  
  // Line 2: MQTT status
  display.setCursor(0, 8);
  display.print("MQTT:");
  if (mqtt.connected()) {
    display.println("OK");
  } else {
    display.println("Off");
  }
  
  display.display();
}

// Reconnect Ethernet (non-blocking)
void reconnectEthernet() {
  static unsigned long lastAttempt = 0;
  
  if (!ETH.linkUp() && (millis() - lastAttempt >= 5000)) {
    lastAttempt = millis();
    Serial.println("ETH lost - checking...");
    // Ethernet auto-reconnects, just log status
  }
}

// Ethernet events
void onEthEvent(WiFiEvent_t event) {
  switch (event) {
    case ARDUINO_EVENT_ETH_GOT_IP:
      Serial.print("IP: ");
      Serial.println(ETH.localIP());
      Serial.print("Web: http://");
      Serial.println(ETH.localIP());
      updateDisplay();  // Update display when IP acquired
      break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      Serial.println("ETH disconnected");
      updateDisplay();  // Update display on disconnect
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
      // Color changed - keep current effect running
      updateLight();
      publishState();
    }
  }
  
  if (String(topic) == TOPIC_EFFECT_SET) {
    currentEffect = message;
    updateLight();  // Immediately apply the new effect
    updateDisplay();  // Update display when effect changes
    publishState();
  }
}

// Effect functions
void effectSolid() {
  CRGB color = CRGB(red, green, blue);
  color.nscale8(brightness);
  fill_solid(leds, config.num_leds, color);
}

void effectRainbow() {
  static uint8_t hue = 0;
  fill_rainbow(leds, config.num_leds, hue, 7);
  for(int i = 0; i < config.num_leds; i++) {
    leds[i].nscale8(brightness);
  }
  hue += map(effectSpeed, 0, 255, 1, 10);
}

void effectRainbowCycle() {
  static uint8_t hue = 0;
  for(int i = 0; i < config.num_leds; i++) {
    leds[i] = CHSV(hue + (i * 256 / config.num_leds), 255, brightness);
  }
  hue += map(effectSpeed, 0, 255, 1, 10);
}

void effectColorFade() {
  static uint8_t hue = 0;
  fill_solid(leds, config.num_leds, CHSV(hue, 255, brightness));
  hue += map(effectSpeed, 0, 255, 1, 5);
}

void effectBreathing() {
  static uint8_t breathPhase = 0;
  uint8_t breathBrightness = quadwave8(breathPhase);
  breathBrightness = map(breathBrightness, 0, 255, 0, brightness);
  
  CRGB color = CRGB(red, green, blue);
  color.nscale8(breathBrightness);
  fill_solid(leds, config.num_leds, color);
  
  breathPhase += map(effectSpeed, 0, 255, 1, 8);
}

void effectChase() {
  static uint8_t position = 0;
  fill_solid(leds, config.num_leds, CRGB::Black);
  
  for(int i = 0; i < 10; i++) {
    int pos = (position + i * 3) % config.num_leds;
    leds[pos] = CRGB(red, green, blue);
    leds[pos].nscale8(brightness);
  }
  
  position = (position + 1) % config.num_leds;
  delay(map(effectSpeed, 0, 255, 100, 10));
}

void effectTwinkle() {
  fadeToBlackBy(leds, config.num_leds, 20);
  
  int numSparkles = map(effectSpeed, 0, 255, 1, 5);
  for(int i = 0; i < numSparkles; i++) {
    int pos = random16(config.num_leds);
    leds[pos] = CRGB(red, green, blue);
    leds[pos].nscale8(brightness);
  }
}

void effectFire() {
  static byte heat[1000];
  if(config.num_leds > 1000) return;
  
  // Cool down
  for(int i = 0; i < config.num_leds; i++) {
    heat[i] = qsub8(heat[i], random8(0, ((55 * 10) / config.num_leds) + 2));
  }
  
  // Heat from each cell drifts up
  for(int k = config.num_leds - 1; k >= 2; k--) {
    heat[k] = (heat[k - 1] + heat[k - 2] + heat[k - 2]) / 3;
  }
  
  // Randomly ignite new sparks
  if(random8() < map(effectSpeed, 0, 255, 60, 200)) {
    int y = random8(7);
    heat[y] = qadd8(heat[y], random8(160, 255));
  }
  
  // Convert heat to LED colors
  for(int j = 0; j < config.num_leds; j++) {
    byte temperature = heat[j];
    byte t192 = scale8_video(temperature, 192);
    
    byte heatramp = t192 & 0x3F;
    heatramp <<= 2;
    
    if(t192 & 0x80) {
      leds[j] = CRGB(255, 255, heatramp);
    } else if(t192 & 0x40) {
      leds[j] = CRGB(255, heatramp, 0);
    } else {
      leds[j] = CRGB(heatramp, 0, 0);
    }
    leds[j].nscale8(brightness);
  }
}

void effectColorWave() {
  static uint16_t offset = 0;
  for(int i = 0; i < config.num_leds; i++) {
    uint8_t brightness_val = sin8((i * 16) + offset);
    leds[i] = CRGB(red, green, blue);
    leds[i].nscale8(scale8(brightness_val, brightness));
  }
  offset += map(effectSpeed, 0, 255, 1, 10);
}

void effectTheaterChase() {
  static uint8_t position = 0;
  fill_solid(leds, config.num_leds, CRGB::Black);
  
  for(int i = position; i < config.num_leds; i += 3) {
    leds[i] = CRGB(red, green, blue);
    leds[i].nscale8(brightness);
  }
  
  position = (position + 1) % 3;
  delay(map(effectSpeed, 0, 255, 200, 50));
}

// Update light with effects
void updateLight() {
  if (!leds) return;
  
  if (!lightOn || brightness == 0) {
    fill_solid(leds, config.num_leds, CRGB::Black);
    FastLED.show();
    return;
  }
  
  // Run selected effect
  if (currentEffect == "solid") {
    effectSolid();
  } else if (currentEffect == "rainbow") {
    effectRainbow();
  } else if (currentEffect == "rainbow_cycle") {
    effectRainbowCycle();
  } else if (currentEffect == "color_fade") {
    effectColorFade();
  } else if (currentEffect == "breathing") {
    effectBreathing();
  } else if (currentEffect == "chase") {
    effectChase();
  } else if (currentEffect == "twinkle") {
    effectTwinkle();
  } else if (currentEffect == "fire") {
    effectFire();
  } else if (currentEffect == "color_wave") {
    effectColorWave();
  } else if (currentEffect == "theater_chase") {
    effectTheaterChase();
  } else {
    effectSolid();  // Default
  }
  
  FastLED.show();
}

// Publish state
void publishState() {
  mqtt.publish(TOPIC_STATE.c_str(), lightOn ? "ON" : "OFF", true);
  mqtt.publish(TOPIC_BRIGHTNESS.c_str(), String(brightness).c_str(), true);
  
  String rgbValue = String(red) + "," + String(green) + "," + String(blue);
  mqtt.publish(TOPIC_RGB.c_str(), rgbValue.c_str(), true);
  
  mqtt.publish(TOPIC_EFFECT.c_str(), currentEffect.c_str(), true);
}

// Connect MQTT (non-blocking)
void connectMQTT() {
  static unsigned long lastAttempt = 0;
  
  // Only try if Ethernet is up
  if (!ETH.linkUp()) return;
  
  if (!mqtt.connected() && (millis() - lastAttempt > 5000)) {
    lastAttempt = millis();
    Serial.print("MQTT...");
    
    if (mqtt.connect(config.device_id, config.mqtt_user, config.mqtt_pass)) {
      Serial.println("OK");
      mqtt.subscribe(TOPIC_SET.c_str());
      mqtt.subscribe(TOPIC_BRIGHTNESS_SET.c_str());
      mqtt.subscribe(TOPIC_RGB_SET.c_str());
      mqtt.subscribe(TOPIC_EFFECT_SET.c_str());
      publishState();
      updateDisplay();  // Update display when MQTT connects
    } else {
      Serial.println("fail");
    }
  }
}

// Web handlers
void handleRoot() {
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>RGB Light</title>";
  html += "<style>*{margin:0;padding:0;box-sizing:border-box}body{font-family:system-ui,sans-serif;background:linear-gradient(135deg,#667eea 0%,#764ba2 100%);min-height:100vh;padding:20px;display:flex;align-items:center;justify-content:center}";
  html += ".c{background:#fff;border-radius:16px;box-shadow:0 20px 60px rgba(0,0,0,.3);max-width:500px;width:100%;padding:40px}h1{color:#333;margin-bottom:10px;font-size:28px}.s{color:#666;margin-bottom:30px;font-size:14px}";
  html += ".g{margin-bottom:20px}label{display:block;color:#555;font-weight:600;margin-bottom:8px;font-size:14px}input{width:100%;padding:12px;border:2px solid #e0e0e0;border-radius:8px;font-size:15px}";
  html += "input:focus{outline:none;border-color:#667eea}.btn{width:100%;padding:14px;background:linear-gradient(135deg,#667eea 0%,#764ba2 100%);color:#fff;border:none;border-radius:8px;font-size:16px;font-weight:600;cursor:pointer;margin-top:10px}";
  html += ".btn:hover{transform:translateY(-2px)}.btn2{background:#6c757d}.i{background:#e7f3ff;border-left:4px solid #2196F3;padding:15px;margin-bottom:25px;border-radius:4px;font-size:13px;color:#0d47a1}";
  html += ".yaml{background:#f8f9fa;border:1px solid #dee2e6;border-radius:8px;padding:20px;margin:25px 0;font-family:monospace;font-size:12px;white-space:pre-wrap;word-wrap:break-word;position:relative}";
  html += ".yaml-title{font-family:system-ui;font-weight:600;color:#333;margin-bottom:10px;font-size:14px}.copy-btn{position:absolute;top:10px;right:10px;padding:6px 12px;background:#667eea;color:#fff;border:none;border-radius:4px;cursor:pointer;font-size:11px}";
  html += ".copy-btn:hover{background:#5568d3}</style></head>";
  html += "<body><div class='c'><h1>🌈 RGB Light</h1><p class='s'>Addressable RGB Config</p><div class='i'><b>IP:</b> " + ETH.localIP().toString() + "<br><b>ID:</b> " + String(config.device_id) + "<br><b>LED Pin:</b> GPIO" + String(LED_DATA_PIN) + "<br><b>OLED:</b> GPIO13(SDA)/GPIO16(SCL)<br><b>LEDs:</b> " + String(config.num_leds) + "<br><br><a href='/control' style='color:#2196F3;text-decoration:none;font-weight:600'>🎨 Open LED Control Panel →</a></div>";
  
  // Home Assistant YAML section
  html += "<div class='yaml-title'>📋 Home Assistant Config (configuration.yaml)</div>";
  html += "<div class='yaml'><button class='copy-btn' onclick='copyYaml()'>Copy</button>";
  html += "mqtt:\n";
  html += "  light:\n";
  html += "    - name: \"" + String(config.device_id) + "\"\n";
  html += "      unique_id: \"" + String(config.device_id) + "_001\"\n";
  html += "      state_topic: \"home/" + String(config.device_id) + "/state\"\n";
  html += "      command_topic: \"home/" + String(config.device_id) + "/set\"\n";
  html += "      brightness_state_topic: \"home/" + String(config.device_id) + "/brightness\"\n";
  html += "      brightness_command_topic: \"home/" + String(config.device_id) + "/brightness/set\"\n";
  html += "      rgb_state_topic: \"home/" + String(config.device_id) + "/rgb\"\n";
  html += "      rgb_command_topic: \"home/" + String(config.device_id) + "/rgb/set\"\n";
  html += "      effect_state_topic: \"home/" + String(config.device_id) + "/effect\"\n";
  html += "      effect_command_topic: \"home/" + String(config.device_id) + "/effect/set\"\n";
  html += "      effect_list:\n";
  html += "        - solid\n";
  html += "        - rainbow\n";
  html += "        - rainbow_cycle\n";
  html += "        - color_fade\n";
  html += "        - breathing\n";
  html += "        - chase\n";
  html += "        - twinkle\n";
  html += "        - fire\n";
  html += "        - color_wave\n";
  html += "        - theater_chase\n";
  html += "      brightness_scale: 255\n";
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
  html += "<div class='g'><label>Number of LEDs</label><input type='number' name='num_leds' value='" + String(config.num_leds) + "' min='1' max='1000'></div>";
  html += "<div class='g'><label>Color Order</label><select name='color_order' style='width:100%;padding:12px;border:2px solid #e0e0e0;border-radius:8px;font-size:15px'>";
  html += "<option value='0'" + String(config.color_order == 0 ? " selected" : "") + ">GRB (WS2812B default)</option>";
  html += "<option value='1'" + String(config.color_order == 1 ? " selected" : "") + ">RGB</option>";
  html += "<option value='2'" + String(config.color_order == 2 ? " selected" : "") + ">BRG</option>";
  html += "<option value='3'" + String(config.color_order == 3 ? " selected" : "") + ">BGR</option>";
  html += "<option value='4'" + String(config.color_order == 4 ? " selected" : "") + ">RBG</option>";
  html += "<option value='5'" + String(config.color_order == 5 ? " selected" : "") + ">GBR</option>";
  html += "</select></div>";
  html += "<button type='submit' class='btn'>💾 Save & Restart</button>";
  html += "<button type='button' class='btn btn2' onclick=\"location.href='/restart'\">🔄 Restart</button></form>";
  html += "<script>function copyYaml(){const t=document.querySelector('.yaml').innerText;const tmp=document.createElement('textarea');tmp.value=t;document.body.appendChild(tmp);tmp.select();document.execCommand('copy');document.body.removeChild(tmp);alert('Copied to clipboard!')}</script>";
  html += "</div></body></html>";
  server.send(200, "text/html", html);
}

void handleSave() {
  if (server.hasArg("mqtt_server")) server.arg("mqtt_server").toCharArray(config.mqtt_server, sizeof(config.mqtt_server));
  if (server.hasArg("mqtt_port")) config.mqtt_port = server.arg("mqtt_port").toInt();
  if (server.hasArg("mqtt_user")) server.arg("mqtt_user").toCharArray(config.mqtt_user, sizeof(config.mqtt_user));
  if (server.hasArg("mqtt_pass")) server.arg("mqtt_pass").toCharArray(config.mqtt_pass, sizeof(config.mqtt_pass));
  if (server.hasArg("device_id")) server.arg("device_id").toCharArray(config.device_id, sizeof(config.device_id));
  if (server.hasArg("num_leds")) config.num_leds = server.arg("num_leds").toInt();
  if (server.hasArg("color_order")) config.color_order = server.arg("color_order").toInt();
  
  // Show saving message on OLED
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("Saving config...");
  display.println("Please wait...");
  display.display();
  
  saveConfig();
  
  // Show restarting message
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("Config saved!");
  display.println("Restarting...");
  display.display();
  
  server.send(200, "text/html", "<h2>Saved! Restarting...</h2><script>setTimeout(()=>location.href='/',3000)</script>");
  delay(1000);
  ESP.restart();
}

void handleRestart() {
  // Show restarting message on OLED
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("Restarting...");
  display.println("Please wait...");
  display.display();
  
  server.send(200, "text/html", "<h2>Restarting...</h2><script>setTimeout(()=>location.href='/',10000)</script>");
  delay(1000);
  ESP.restart();
}

void handleControl() {
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>LED Control</title>";
  html += "<style>*{margin:0;padding:0;box-sizing:border-box}body{font-family:system-ui,sans-serif;background:linear-gradient(135deg,#667eea 0%,#764ba2 100%);min-height:100vh;padding:20px}";
  html += ".container{max-width:600px;margin:0 auto;background:#fff;border-radius:16px;padding:30px;box-shadow:0 20px 60px rgba(0,0,0,.3)}";
  html += "h1{color:#333;margin-bottom:20px;font-size:24px}";
  html += ".control-group{margin-bottom:25px}label{display:block;color:#555;font-weight:600;margin-bottom:10px;font-size:14px}";
  html += "input[type=range]{width:100%;height:8px;border-radius:4px;background:#e0e0e0;outline:none;-webkit-appearance:none}";
  html += "input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;appearance:none;width:20px;height:20px;border-radius:50%;background:#667eea;cursor:pointer}";
  html += "input[type=range]::-moz-range-thumb{width:20px;height:20px;border-radius:50%;background:#667eea;cursor:pointer;border:none}";
  html += ".value-display{display:inline-block;min-width:50px;padding:4px 12px;background:#f0f0f0;border-radius:4px;margin-left:10px;font-size:14px;font-weight:600}";
  html += ".color-preview{width:100%;height:60px;border-radius:8px;margin-top:10px;border:2px solid #e0e0e0}";
  html += "select{width:100%;padding:12px;border:2px solid #e0e0e0;border-radius:8px;font-size:15px;background:#fff}";
  html += ".btn-group{display:flex;gap:10px;margin-top:20px}.btn{flex:1;padding:14px;border:none;border-radius:8px;font-size:16px;font-weight:600;cursor:pointer}";
  html += ".btn-on{background:#10b981;color:#fff}.btn-off{background:#ef4444;color:#fff}.btn-back{background:#6c757d;color:#fff}";
  html += ".btn:hover{transform:translateY(-2px);transition:transform .2s}";
  html += ".status{padding:15px;background:#e7f3ff;border-left:4px solid #2196F3;border-radius:4px;margin-bottom:20px;font-size:13px;color:#0d47a1}";
  html += "</style></head><body><div class='container'>";
  html += "<h1>🎨 LED Control Panel</h1>";
  html += "<div class='status'><b>Mode:</b> Local Control (No MQTT needed)<br><b>Status:</b> " + String(lightOn ? "ON" : "OFF") + "</div>";
  
  // Power buttons
  html += "<div class='btn-group'>";
  html += "<button class='btn btn-on' onclick='setPower(true)'>💡 Turn ON</button>";
  html += "<button class='btn btn-off' onclick='setPower(false)'>⚫ Turn OFF</button>";
  html += "</div>";
  
  // Brightness
  html += "<div class='control-group'><label>Brightness <span class='value-display' id='bri-val'>" + String(brightness) + "</span></label>";
  html += "<input type='range' min='0' max='255' value='" + String(brightness) + "' oninput='updateBrightness(this.value)'></div>";
  
  // Color picker
  html += "<div class='control-group'><label>Color</label>";
  html += "<div style='display:flex;gap:10px'>";
  html += "<div style='flex:1'><label style='font-size:12px;margin-bottom:5px'>Red <span class='value-display' id='r-val'>" + String(red) + "</span></label>";
  html += "<input type='range' min='0' max='255' value='" + String(red) + "' oninput='updateColor()'></div>";
  html += "<div style='flex:1'><label style='font-size:12px;margin-bottom:5px'>Green <span class='value-display' id='g-val'>" + String(green) + "</span></label>";
  html += "<input type='range' min='0' max='255' value='" + String(green) + "' oninput='updateColor()'></div>";
  html += "<div style='flex:1'><label style='font-size:12px;margin-bottom:5px'>Blue <span class='value-display' id='b-val'>" + String(blue) + "</span></label>";
  html += "<input type='range' min='0' max='255' value='" + String(blue) + "' oninput='updateColor()'></div>";
  html += "</div><div class='color-preview' id='preview'></div></div>";
  
  // Effect selector
  html += "<div class='control-group'><label>Effect</label><select onchange='setEffect(this.value)'>";
  html += "<option value='solid'" + String(currentEffect == "solid" ? " selected" : "") + ">Solid Color</option>";
  html += "<option value='rainbow'" + String(currentEffect == "rainbow" ? " selected" : "") + ">Rainbow</option>";
  html += "<option value='rainbow_cycle'" + String(currentEffect == "rainbow_cycle" ? " selected" : "") + ">Rainbow Cycle</option>";
  html += "<option value='color_fade'" + String(currentEffect == "color_fade" ? " selected" : "") + ">Color Fade</option>";
  html += "<option value='breathing'" + String(currentEffect == "breathing" ? " selected" : "") + ">Breathing</option>";
  html += "<option value='chase'" + String(currentEffect == "chase" ? " selected" : "") + ">Chase</option>";
  html += "<option value='twinkle'" + String(currentEffect == "twinkle" ? " selected" : "") + ">Twinkle</option>";
  html += "<option value='fire'" + String(currentEffect == "fire" ? " selected" : "") + ">Fire</option>";
  html += "<option value='color_wave'" + String(currentEffect == "color_wave" ? " selected" : "") + ">Color Wave</option>";
  html += "<option value='theater_chase'" + String(currentEffect == "theater_chase" ? " selected" : "") + ">Theater Chase</option>";
  html += "</select></div>";
  
  // Back button
  html += "<button class='btn btn-back' onclick=\"location.href='/'\">← Back to Config</button>";
  
  html += "</div>";
  
  // JavaScript
  html += "<script>";
  html += "function updatePreview(){const r=document.querySelectorAll('input[type=range]')[1].value;";
  html += "const g=document.querySelectorAll('input[type=range]')[2].value;";
  html += "const b=document.querySelectorAll('input[type=range]')[3].value;";
  html += "document.getElementById('preview').style.background='rgb('+r+','+g+','+b+')';}";
  html += "updatePreview();";
  html += "function setPower(on){fetch('/api/power?state='+(on?'on':'off')).then(()=>setTimeout(()=>location.reload(),500));}";
  html += "function updateBrightness(v){document.getElementById('bri-val').textContent=v;fetch('/api/brightness?value='+v);}";
  html += "function updateColor(){const r=document.querySelectorAll('input[type=range]')[1].value;";
  html += "const g=document.querySelectorAll('input[type=range]')[2].value;";
  html += "const b=document.querySelectorAll('input[type=range]')[3].value;";
  html += "document.getElementById('r-val').textContent=r;document.getElementById('g-val').textContent=g;document.getElementById('b-val').textContent=b;";
  html += "updatePreview();fetch('/api/color?r='+r+'&g='+g+'&b='+b);}";
  html += "function setEffect(e){fetch('/api/effect?name='+e).then(()=>setTimeout(()=>location.reload(),500));}";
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
    // Color changed - keep current effect running
    updateLight();
    server.send(200, "text/plain", "OK");
  }
}

void handleApiEffect() {
  if (server.hasArg("name")) {
    currentEffect = server.arg("name");
    updateLight();  // Immediately apply the new effect
    updateDisplay();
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
  server.on("/api/effect", handleApiEffect);
  server.begin();
  Serial.println("Web server started");
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n=== Addressable RGB Light with OLED ===");
  
  // Initialize I2C for OLED
  Wire.begin(OLED_SDA, OLED_SCL);
  
  // Initialize OLED
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println("OLED init failed!");
  } else {
    Serial.println("OLED initialized");
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println("Initializing...");
    display.println("Please wait...");
    display.display();
  }
  
  loadConfig();
  
  // Allocate LED array dynamically
  if (leds) delete[] leds;
  leds = new CRGB[config.num_leds];
  
  // Initialize FastLED with runtime color order but compile-time pin
  switch(config.color_order) {
    case 0: FastLED.addLeds<WS2812B, LED_DATA_PIN, GRB>(leds, config.num_leds); break;
    case 1: FastLED.addLeds<WS2812B, LED_DATA_PIN, RGB>(leds, config.num_leds); break;
    case 2: FastLED.addLeds<WS2812B, LED_DATA_PIN, BRG>(leds, config.num_leds); break;
    case 3: FastLED.addLeds<WS2812B, LED_DATA_PIN, BGR>(leds, config.num_leds); break;
    case 4: FastLED.addLeds<WS2812B, LED_DATA_PIN, RBG>(leds, config.num_leds); break;
    case 5: FastLED.addLeds<WS2812B, LED_DATA_PIN, GBR>(leds, config.num_leds); break;
    default: FastLED.addLeds<WS2812B, LED_DATA_PIN, GRB>(leds, config.num_leds); break;
  }
  
  FastLED.setBrightness(255);
  fill_solid(leds, config.num_leds, CRGB::Black);
  FastLED.show();
  
  const char* colorOrders[] = {"GRB", "RGB", "BRG", "BGR", "RBG", "GBR"};
  Serial.print("FastLED initialized: ");
  Serial.print(config.num_leds);
  Serial.print(" LEDs on GPIO");
  Serial.print(LED_DATA_PIN);
  Serial.print(" with color order ");
  Serial.println(colorOrders[config.color_order]);
  
  // Update OLED
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("Connecting ETH...");
  display.display();
  
  WiFi.onEvent(onEthEvent);
  ETH.begin(ETH_PHY_ADDR, ETH_PHY_POWER, ETH_PHY_MDC, ETH_PHY_MDIO, ETH_PHY_TYPE, ETH_CLK_MODE);
  
  Serial.print("Waiting ETH");
  updateDisplay();  // Show "No ETH" while waiting
  
  unsigned long ethWaitStart = millis();
  while (!ETH.linkUp()) {
    Serial.print(".");
    
    // Update display every second while waiting
    if (millis() - lastDisplayUpdate >= 1000) {
      updateDisplay();
      lastDisplayUpdate = millis();
    }
    
    delay(500);
  }
  Serial.println("OK!");
  
  setupWebServer();
  
  mqtt.setServer(config.mqtt_server, config.mqtt_port);
  mqtt.setCallback(mqttCallback);
  
  Serial.println("Ready!");
  updateDisplay();  // Initial display update
}

void loop() {
  server.handleClient();
  
  // Auto-reconnect MQTT
  connectMQTT();
  
  // Process MQTT messages if connected
  if (mqtt.connected()) {
    mqtt.loop();
  }
  
  // Update display every 5 seconds
  if (millis() - lastDisplayUpdate >= DISPLAY_INTERVAL) {
    updateDisplay();
    lastDisplayUpdate = millis();
  }
  
  // Update LEDs based on current effect
  if (lightOn) {
    if (currentEffect == "solid") {
      // For solid color, only update once when color/brightness changes
      static uint8_t lastRed = 0, lastGreen = 0, lastBlue = 0, lastBrightness = 0;
      if (red != lastRed || green != lastGreen || blue != lastBlue || brightness != lastBrightness) {
        updateLight();
        lastRed = red;
        lastGreen = green;
        lastBlue = blue;
        lastBrightness = brightness;
      }
    } else {
      // For animated effects, continuously update
      updateLight();
      delay(10);  // Small delay for smooth animations
    }
  }
}