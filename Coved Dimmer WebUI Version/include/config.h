#ifndef CONFIG_H
#define CONFIG_H

// MQTT Configuration
#define MQTT_SERVER "192.168.1.10"
#define MQTT_PORT 1883
#define MQTT_USERNAME "YOUR_MQTT_USER"
#define MQTT_PASSWORD "YOUR_MQTT_PASSWORD"
#define MQTT_CLIENT_ID "covedlight"

// Hardware Configuration - Single Channel
#define LED_PWM_PIN 5            // GPIO16 connected to MOSFET gate (via 330Ω resistor)
#define PWM_CHANNEL 0            // LEDC channel
#define PWM_FREQUENCY 1000       // 1kHz PWM frequency
#define PWM_RESOLUTION 8         // 8-bit resolution (0-255)

// Web Server
#define WEB_SERVER_PORT 80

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