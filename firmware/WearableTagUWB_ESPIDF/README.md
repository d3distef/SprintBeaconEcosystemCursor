# WearableTagUWB - ESP-IDF Implementation

ESP-IDF native implementation of the Sprint Beacon wearable tag firmware for the Waveshare ESP32-S3 Touch LCD 1.69" board.

## Hardware

- **Board**: Waveshare ESP32-S3 Touch LCD 1.69"
- **Display**: ST7789 240x280 IPS LCD
- **Touch**: CST816T capacitive touch controller
- **IMU**: QMI8658 accelerometer/gyro
- **UWB**: REYAX UWB module (UART)

## Pin Configuration

All pin definitions are in `main/board_pins.h`:

- **LCD**: DC=4, CS=5, SCK=6, MOSI=7, RST=8, BL=15
- **I2C**: SDA=11, SCL=10 (shared by Touch and IMU)
- **Touch**: RST=13, INT=14
- **UWB**: RX=17, TX=18, 115200 baud
- **Button**: BOOT=0 (GPIO0)

## Building and Flashing

### Prerequisites

- ESP-IDF v5.0 or later
- Python 3.8+

### Build Commands

```bash
cd firmware/WearableTagUWB_ESPIDF
idf.py set-target esp32s3
idf.py menuconfig  # Configure WiFi SSID/password and debug mode
idf.py build
idf.py flash monitor
```

### Configuration

Use `idf.py menuconfig` to configure:

- **WiFi SSID** (`WIFI_SSID`): Your WiFi network name
- **WiFi Password** (`WIFI_PASSWORD`): Your WiFi password
- **Debug Mode** (`DEBUG_MODE`): 
  - `0` = No debug output
  - `1` = Serial/UART only
  - `2` = Serial + Web logger
- **mDNS Hostname** (`MDNS_HOSTNAME`): Default is "sprint-tag"

## OTA Updates

OTA updates are **disabled by default** for security. To enable OTA mode:

1. **Hold the BOOT button (GPIO0) for >= 5 seconds** while the device is running
2. The device will enter OTA mode and start an HTTP server
3. Upload firmware via POST to `http://<device-ip>/ota`

**Note**: OTA endpoint is only active after button hold. In normal operation, the `/ota` endpoint is not available.

## Web Interface

When WiFi is connected (STA or AP fallback), the device provides:

- **`/health`**: Health check endpoint (always available)
- **`/log`**: Real-time log streaming via Server-Sent Events (SSE) - only if `DEBUG_MODE == 2`

### Access Methods

1. **mDNS**: `http://sprint-tag.local/health` (if mDNS works on your network)
2. **AP Fallback**: If STA connection fails, connect to `sprint-tag-debug` AP (open, no password) and access `http://192.168.4.1/health`
3. **Direct IP**: Check serial output for IP address

## Architecture

### Tasks

- **`ui_task`**: Updates display at ~10Hz
- **`touch_task`**: Processes touch events (IRQ-gated, ~83Hz polling)
- **`uwb_task`**: Parses UWB UART commands
- **`imu_task`**: Reads accelerometer at 20Hz during RUNNING state
- **`split_tx_task`**: Sends split data at 20Hz during RUNNING state
- **`button_task`**: Detects button hold for OTA entry

### State Machine

**Run States**:
- `DISARMED`: Idle, waiting for ARM command
- `ARMED_COUNTDOWN`: Countdown phase
- `ARMED_RUNNING`: Active run, sending splits
- `WAIT_RESET`: Waiting for reset command

**UI Screens**:
- `HOME`: Shows state, user, paired status
- `USER_SELECT`: Select runner (0-9)
- `ARM`: Ready to arm
- `RUNNING`: Shows elapsed time, splits, accel
- `RESULTS`: Final results display

## Features

- ✅ WiFi STA with AP fallback
- ✅ mDNS service discovery
- ✅ Web server with health and log endpoints
- ✅ OTA updates (button-gated)
- ✅ Touch input (IRQ-gated, debounced)
- ✅ IMU acceleration reading
- ✅ UWB UART communication
- ✅ NVS preferences storage
- ✅ Lightweight UI (no LVGL)

## Known Limitations

- Touch debounce: 35ms minimum between touches
- Screen change cooldown: 250ms touch ignore after screen change
- UWB parsing: Basic line-based parser (may need enhancement for complex protocols)
- IMU: Simplified initialization (may need calibration)
- OTA: No progress indication on display (only serial logs)

## Troubleshooting

### Build Errors

- Ensure ESP-IDF is properly installed and sourced
- Check that all components are in place (`components/st7789/`)
- Verify SPIFFS partition exists in `partitions.csv`

### WiFi Issues

- Check SSID/password in `menuconfig`
- If STA fails, device will automatically create AP `sprint-tag-debug`
- Check serial output for connection status

### Touch Not Working

- Verify I2C bus is initialized correctly
- Check TP_INT and TP_RST pins
- Ensure touch controller is powered

### Display Issues

- Verify SPI pins are correct
- Check backlight pin (LCD_BL)
- Ensure SPIFFS is mounted and fonts are present

## Development

This project is based on the Waveshare ESP-IDF ST7789 demo. The original demo code has been replaced with application-specific logic while maintaining the display initialization approach.

For reference implementations, see:
- `ESP32-S3-Touch-LCD-1.69_Demo/ESP-IDF/01_ESP_IDF_ST7789`
- `firmware/WearableTagUWB` (Arduino sketch reference)
