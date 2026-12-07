# ESP32 Light Controllers

Five ESP32 firmwares (PlatformIO) for architectural LED lighting, controlled over **MQTT** (Home Assistant-friendly),
each with its own documentation.

| Folder | What it drives | Notes |
|---|---|---|
| `CCT Coved Light` | Tunable-white (CCT: warm/cool) LED strips | Web setup page, settings saved in flash · docs: `CCT_Coved_Light_Documentation.pdf` |
| `Coved Dimmer` | Single-channel dimmable LED strip (PWM) | Minimal MQTT dimmer |
| `Coved Dimmer WebUI Version` | Single-channel dimmer + web configuration | Set Wi-Fi/MQTT/device ID/PWM frequency from the browser · docs: `Coved Dimmer Documentation.pdf` |
| `LED_Data Coved` | Addressable RGB strips (WS2812B etc.) | Olimex ESP32-POE (Ethernet), OLED status, web setup page · docs: `Addressable_RGB_Light_Documentation.pdf` |
| `RGBW Normal` | 4-channel RGBW strips (PWM) | MQTT colour + white control, web setup page |

## Build & flash
1. Install [PlatformIO](https://platformio.org/) (VS Code extension or CLI).
2. Open a folder, edit `include/config.h` (Wi-Fi, MQTT broker, pins, LED count) — placeholders like `YOUR_WIFI_SSID` must be replaced.
3. `pio run -t upload` (USB), then `pio device monitor` to see the device's IP.

> Credentials in this repo are placeholders. Never commit real Wi-Fi or MQTT passwords.
