# SprintBeaconCommon Library

Common modules for Sprint Beacon firmware (UWB, LED, OTA, BLE, Logging).

## Installation

This library must be installed in your Arduino libraries folder for the IDE to find it.

### Windows
1. Copy the entire `SprintBeaconCommon` folder to:
   ```
   C:\Users\<YourUsername>\Documents\Arduino\libraries\SprintBeaconCommon
   ```
2. Restart Arduino IDE

### macOS/Linux
1. Copy the entire `SprintBeaconCommon` folder to:
   ```
   ~/Arduino/libraries/SprintBeaconCommon
   ```
2. Restart Arduino IDE

## Structure

- Headers are in the library root (e.g., `UwbReyax.h`)
- Source files are in `src/` (e.g., `src/UwbReyax.cpp`)
- Include in sketches: `#include "../common/UwbReyax.h"`

## Dependencies

- FastLED
- NimBLE-Arduino
- WebSocketsServer (for DEBUG_MODE=2)

## Modules

- **UwbReyax**: UWB/REYAX communication, AT commands, parsing
- **LedMatrix8x8**: LED matrix mapping and animations
- **OtaSupport**: WiFi and ArduinoOTA setup
- **BleUtils**: BLE characteristic helpers and utilities
- **SBLog**: Web-based debug logging (DEBUG_MODE=2)
- **Diag**: Unified debug facade (DIAGD/I/W/E macros)
