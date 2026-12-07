#ifndef CONFIG_H
#define CONFIG_H

// WiFi Configuration (backup - Ethernet is primary)
#define WIFI_SSID "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

// MQTT Configuration
#define MQTT_SERVER "192.168.1.10"
#define MQTT_PORT 1883
#define MQTT_USERNAME "YOUR_MQTT_USER"
#define MQTT_PASSWORD "YOUR_MQTT_PASSWORD"
#define MQTT_CLIENT_ID "cct_covedlight"

// MQTT Topics
#define MQTT_TOPIC_STATE "home/cctlight/state"
#define MQTT_TOPIC_SET "home/cctlight/set"
#define MQTT_TOPIC_BRIGHTNESS "home/cctlight/brightness"
#define MQTT_TOPIC_BRIGHTNESS_SET "home/cctlight/brightness/set"
#define MQTT_TOPIC_COLOR_TEMP "home/cctlight/color_temp"
#define MQTT_TOPIC_COLOR_TEMP_SET "home/cctlight/color_temp/set"

// Hardware Configuration - Dual Channel CCT
#define WARM_PWM_PIN 4           // GPIO4 connected to warm MOSFET gate (via 330Ω resistor)
#define COLD_PWM_PIN 5           // GPIO5 connected to cold MOSFET gate (via 330Ω resistor)
#define WARM_PWM_CHANNEL 0       // LEDC channel for warm
#define COLD_PWM_CHANNEL 1       // LEDC channel for cold
#define PWM_FREQUENCY 1000       // 1kHz PWM frequency
#define PWM_RESOLUTION 8         // 8-bit resolution (0-255)

// Color Temperature Range (in mireds)
#define COLOR_TEMP_MIN 153       // 6500K (cool white)
#define COLOR_TEMP_MAX 500       // 2000K (warm white)

// Ethernet Configuration for Olimex ESP32-POE
#define ETH_PHY_TYPE ETH_PHY_LAN8720
#define ETH_PHY_ADDR 0
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_POWER 12
#define ETH_CLK_MODE ETH_CLOCK_GPIO17_OUT

// OLED Display settings
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 16
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C
#define OLED_SDA 13
#define OLED_SCL 16

#endif