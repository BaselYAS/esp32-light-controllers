#ifndef CONFIG_H
#define CONFIG_H

// WiFi Configuration (backup - Ethernet is primary)
#define WIFI_SSID "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

// MQTT Configuration
#define MQTT_SERVER "192.168.1.10"  // Change to your MQTT broker IP
#define MQTT_PORT 1883
#define MQTT_USERNAME "YOUR_MQTT_USER"  // Optional - comment out if not needed
#define MQTT_PASSWORD "YOUR_MQTT_PASSWORD"  // Optional - comment out if not needed
#define MQTT_CLIENT_ID "covedlight"

// MQTT Topics
#define MQTT_TOPIC_STATE "home/covedlight/state"
#define MQTT_TOPIC_SET "home/covedlight/set"
#define MQTT_TOPIC_BRIGHTNESS "home/covedlight/brightness"
#define MQTT_TOPIC_BRIGHTNESS_SET "home/covedlight/brightness/set"

// Hardware Configuration
#define LED_PWM_PIN 5            // GPIO4 connected to MOSFET gate (via 330Ω resistor)
#define PWM_CHANNEL 0            // LEDC channel
#define PWM_FREQUENCY 1000       // 1kHz PWM frequency
#define PWM_RESOLUTION 8         // 8-bit resolution (0-255)

// Ethernet Configuration for Olimex ESP32-POE
#define ETH_PHY_TYPE ETH_PHY_LAN8720
#define ETH_PHY_ADDR 0
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_POWER 12
#define ETH_CLK_MODE ETH_CLOCK_GPIO17_OUT

#endif
