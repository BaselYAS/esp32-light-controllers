#ifndef CONFIG_H
#define CONFIG_H

// Hardware Configuration - Addressable RGB
#define LED_DATA_PIN 5           // GPIO5 connected to LED strip Data In (via 330Ω resistor recommended)
#define NUM_LEDS 60              // Number of LEDs in your strip (adjust this!)
#define LED_TYPE WS2812B         // LED strip type (WS2812B, WS2815, SK6812, etc.)
#define COLOR_ORDER GRB          // Color order (GRB for WS2812B, RGB for others)

// OLED Display Configuration
#define OLED_SDA 13              // GPIO13 for I2C SDA
#define OLED_SCL 16              // GPIO16 for I2C SCL

// Ethernet Configuration for Olimex ESP32-POE
#define ETH_PHY_TYPE ETH_PHY_LAN8720
#define ETH_PHY_ADDR 0
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_POWER 12
#define ETH_CLK_MODE ETH_CLOCK_GPIO17_OUT

// Web Server Port
#define WEB_SERVER_PORT 80

// OLED Display settings
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 16
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

#endif