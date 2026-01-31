# Wearable Tag UWB Firmware

Optional wearable device for high-frequency split data and acceleration logging.

## Hardware

- Waveshare ESP32-S3 1.69" LCD Dev Board
  - ESP32-S3R8 @ 240MHz
  - 8MB PSRAM, 16MB Flash
  - ST7789V2 LCD (240x280, SPI)
  - CST816T Touch Controller (I2C)
  - QMI8658 6-axis IMU (I2C)
  - REYAX UWB module (UART)

## Library Dependencies

1. **Arduino_GFX_Library** - For ST7789V2 LCD display
   - Install via Arduino Library Manager: `Arduino_GFX_Library` by moononournation
   - **No configuration needed!** Uses `pin_config.h` directly (same as Waveshare examples)
   - Much simpler than TFT_eSPI - no User_Setup.h required
   - Pin mappings from `pin_config.h`: DC=4, CS=5, SCK=6, MOSI=7, RST=8, BL=15

2. **Arduino_DriveBus_Library** - For CST816T touch controller
   - Install via Arduino Library Manager: `Arduino_DriveBus_Library` by moononournation
   - **No configuration needed!** Works seamlessly with Arduino_GFX_Library
   - Touch pins from `pin_config.h`: SDA=11, SCL=10, RST=13, INT=14

3. **Standard Arduino libraries** (included):
   - WiFi, ArduinoOTA, Preferences, Wire, SPI

## Configuration

1. **WiFi credentials**: Edit `../common/secrets.h` (same as other targets)

2. **UWB configuration**: 
   - Set `DEBUG_FIXED_UWB = true` for hardcoded network/address
   - Or set to `false` to use NVS pairing (future feature)

3. **Split frequency**: Adjust `SPLIT_INTERVAL_MS` (default 50ms = 20Hz)

## Features

- **High-frequency splits**: Sends split packets at configurable rate (10-50Hz)
- **Acceleration logging**: Samples IMU at 200Hz, stores in PSRAM ring buffer
- **Touchscreen UI**: User selection, arming, results display
- **User identity**: Sends user ID to Anchor for result attribution
- **Synchronized arming**: Receives ARM_COUNTDOWN, GO, RESET from Anchor

## UWB Protocol Extensions

### Wearable → Anchor Packets

1. **Split packets**: `"S####A##"` (8 bytes)
   - `S####` = split age in ms (0000-9999)
   - `A##` = quantized accel magnitude (00-99 = 0.0-9.9g)

2. **User identity**: `"U##"` (3 bytes)
   - `##` = user ID (00-99)

3. **Arm request**: `"ARM"` (3 bytes)
   - Requests system arming from Anchor

### Anchor → Wearable Commands

- Uses existing `UwbCommand` enum:
  - `ARM_COUNTDOWN` (C####)
  - `GO`
  - `RESET`

## Integration Notes

- **Anchor remains primary**: Mobile app connects to Anchor via BLE
- **Wearable is optional**: System works with only Anchor + Tag
- **No BLE on wearable**: All communication via UWB
- **Touchscreen optional**: Device can operate via app-only arming

## Anchor Firmware Modifications (Future)

To fully support wearable split data and user identity, Anchor firmware may need:

1. **Split packet parsing**: Parse `"S####A##"` format from wearable packets
2. **User ID storage**: Store user ID with run results
3. **Result reporting**: Include user ID in BLE status JSON

These are minimal additions and don't break existing Tag/Anchor flow.
