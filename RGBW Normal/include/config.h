#ifndef CONFIG_H
#define CONFIG_H

// MQTT Configuration
#define MQTT_SERVER "192.168.1.10"
#define MQTT_PORT 1883
#define MQTT_USERNAME "YOUR_MQTT_USER"
#define MQTT_PASSWORD "YOUR_MQTT_PASSWORD"
#define MQTT_CLIENT_ID "rgbwlight"

// Hardware Configuration - RGBW (4 channels)
#define RED_PWM_PIN 4            // GPIO4 for Red
#define GREEN_PWM_PIN 5          // GPIO5 for Green
#define BLUE_PWM_PIN 14          // GPIO14 for Blue
#define WHITE_PWM_PIN 15         // GPIO15 for White

#define RED_PWM_CHANNEL 0        // LEDC channel for Red
#define GREEN_PWM_CHANNEL 1      // LEDC channel for Green
#define BLUE_PWM_CHANNEL 2       // LEDC channel for Blue
#define WHITE_PWM_CHANNEL 3      // LEDC channel for White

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

#endif