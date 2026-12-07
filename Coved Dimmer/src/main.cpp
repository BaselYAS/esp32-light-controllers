#include <Arduino.h>
#include <ETH.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "config.h"

// Global objects
WiFiClient ethClient;
PubSubClient mqtt(ethClient);

// Forward declarations
void updateLight();
void publishState();
void connectMQTT();
void mqttCallback(char* topic, byte* payload, unsigned int length);
void onEthEvent(WiFiEvent_t event);

// Light state
bool lightOn = false;
uint8_t brightness = 255;  // 0-255

// Ethernet event handler
void onEthEvent(WiFiEvent_t event) {
  switch (event) {
    case ARDUINO_EVENT_ETH_START:
      Serial.println("ETH Started");
      ETH.setHostname(MQTT_CLIENT_ID);
      break;
    case ARDUINO_EVENT_ETH_CONNECTED:
      Serial.println("ETH Connected");
      break;
    case ARDUINO_EVENT_ETH_GOT_IP:
      Serial.print("ETH IP: ");
      Serial.println(ETH.localIP());
      Serial.print("ETH Speed: ");
      Serial.print(ETH.linkSpeed());
      Serial.println("Mbps");
      break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      Serial.println("ETH Disconnected");
      break;
    case ARDUINO_EVENT_ETH_STOP:
      Serial.println("ETH Stopped");
      break;
    default:
      break;
  }
}

// MQTT callback for incoming messages
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  
  Serial.print("MQTT message on topic: ");
  Serial.print(topic);
  Serial.print(" | Message: ");
  Serial.println(message);

  // Handle state commands (ON/OFF)
  if (strcmp(topic, MQTT_TOPIC_SET) == 0) {
    if (message == "ON") {
      lightOn = true;
      updateLight();
      publishState();
    } else if (message == "OFF") {
      lightOn = false;
      updateLight();
      publishState();
    }
  }
  
  // Handle brightness commands (0-255)
  if (strcmp(topic, MQTT_TOPIC_BRIGHTNESS_SET) == 0) {
    int newBrightness = message.toInt();
    if (newBrightness >= 0 && newBrightness <= 255) {
      brightness = newBrightness;
      if (brightness > 0 && !lightOn) {
        lightOn = true;  // Turn on if brightness is set while off
      }
      updateLight();
      publishState();
    }
  }
}

// Update the physical light based on state
void updateLight() {
  uint8_t pwmValue = lightOn ? brightness : 0;
  ledcWrite(PWM_CHANNEL, pwmValue);
  
  Serial.print("Light updated - State: ");
  Serial.print(lightOn ? "ON" : "OFF");
  Serial.print(" | Brightness: ");
  Serial.print(brightness);
  Serial.print(" | PWM: ");
  Serial.println(pwmValue);
}

// Publish current state to MQTT
void publishState() {
  mqtt.publish(MQTT_TOPIC_STATE, lightOn ? "ON" : "OFF", true);
  mqtt.publish(MQTT_TOPIC_BRIGHTNESS, String(brightness).c_str(), true);
  Serial.println("Published state to MQTT");
}

// Connect to MQTT broker
void connectMQTT() {
  while (!mqtt.connected()) {
    Serial.print("Connecting to MQTT broker...");
    
    bool connected = false;
    #if defined(MQTT_USERNAME) && defined(MQTT_PASSWORD)
      connected = mqtt.connect(MQTT_CLIENT_ID, MQTT_USERNAME, MQTT_PASSWORD);
    #else
      connected = mqtt.connect(MQTT_CLIENT_ID);
    #endif
    
    if (connected) {
      Serial.println("connected!");
      
      // Subscribe to control topics
      mqtt.subscribe(MQTT_TOPIC_SET);
      mqtt.subscribe(MQTT_TOPIC_BRIGHTNESS_SET);
      
      // Publish initial state
      publishState();
      
    } else {
      Serial.print("failed, rc=");
      Serial.print(mqtt.state());
      Serial.println(" - retrying in 5 seconds");
      delay(5000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n\n=== Coved Light Controller ===");
  
  // Configure PWM for LED control
  ledcSetup(PWM_CHANNEL, PWM_FREQUENCY, PWM_RESOLUTION);
  ledcAttachPin(LED_PWM_PIN, PWM_CHANNEL);
  ledcWrite(PWM_CHANNEL, 0);  // Start with light off
  Serial.println("PWM configured on GPIO16");
  
  // Initialize Ethernet
  WiFi.onEvent(onEthEvent);
  ETH.begin(ETH_PHY_ADDR, ETH_PHY_POWER, ETH_PHY_MDC, ETH_PHY_MDIO, ETH_PHY_TYPE, ETH_CLK_MODE);
  Serial.println("Ethernet initialization started");
  
  // Wait for Ethernet connection
  Serial.print("Waiting for Ethernet connection");
  while (!ETH.linkUp()) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\nEthernet connected!");
  
  // Configure MQTT
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  
  Serial.println("Setup complete!");
}

void loop() {
  // Maintain MQTT connection
  if (!mqtt.connected()) {
    connectMQTT();
  }
  mqtt.loop();
  
  // You can add other custom control logic here
  // For example:
  // - Time-based dimming schedules
  // - Motion sensor integration
  // - Button controls
  // - Fade effects
}
