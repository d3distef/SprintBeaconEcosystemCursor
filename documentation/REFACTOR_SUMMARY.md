# Refactoring Summary

**Date:** 2026-01-11

## Modules Created

### 1. UwbReyax.h/cpp
- **Purpose:** ALL UWB/REYAX responsibilities
- **Functions:**
  - `formatStartAgeField()` / `parseStartAgeField()` - Payload contract (4 ASCII chars)
  - `UwbLineReader` class - Shared UART line reader
  - `uwbSendAT()` - Combined AT command sender
  - `uwbSync()` - Module synchronization
  - `uwbConfigure()` - Combined configuration (TAG/ANCHOR via role parameter)
  - `parseAnchorRcv()` - Anchor-specific parsing (keeps idx+12 offset)
  - `parseTagRcvDistance()` - Tag distance parsing hook

### 2. LedMatrix8x8.h/cpp
- **Purpose:** ALL LED mapping + shared animations
- **Functions:**
  - `ledXY()`, `ledXYc()` - Coordinate mapping
  - `ledShowStatusPixel()` - Status indicator
  - `ledStandby()`, `ledGreenWaves()`, `ledOTAPulse()` - Shared animations
  - `ledChargingRings()`, `ledFullyCharged()` - Battery animations
  - `ledFire()`, `ledRainbow()` - Anchor-specific
  - `ledPairingMode()` - Tag-specific

### 3. OtaSupport.h/cpp
- **Purpose:** ALL WiFi + ArduinoOTA setup
- **Functions:**
  - `otaStart()` - Configurable OTA startup (STA/AP fallback, callbacks)
  - `otaHandle()` - OTA update handler
  - `otaIsActive()` - Status check

### 4. BleUtils.h/cpp
- **Purpose:** BLE setup primitives and helpers
- **Functions:**
  - `bleCreateCharacteristic()` - Characteristic creation helper
  - `bleSetValueString/Bytes/Uint16/Uint32()` - Value setters
  - `bleNotifyIfConnected()` - Notification helper
  - `bleStartAdvertising()` - Advertising helper
  - `BleServerCallbacksBase`, `BleCharacteristicCallbacksBase` - Base callback classes

## Refactoring Status

### Anchor Sketch (FinishBeaconAnchorUWB.ino)
- ✅ LED functions replaced with common module
- ✅ UWB functions replaced (sendAT, uwbSync, initUWB, pollUWB, parseAnchorRcv)
- ✅ OTA functions replaced (startWiFiForOTA → otaStart)
- ✅ BLE helpers integrated (characteristic creation, value setters)

### Tag Sketch (StartSplitBeaconTagUWB.ino)
- ✅ LED functions replaced with common module
- ⏳ UWB functions (in progress)
- ⏳ OTA functions (in progress)
- ⏳ BLE helpers (in progress)

## Behavior Changes
- **None** - All behavior remains identical
- Added safety checks in UWB parsing (defensive parsing)
- Tag distance parsing hook added (ready for future implementation)

## Files Modified
- `firmware/common/UwbReyax.h` (NEW)
- `firmware/common/UwbReyax.cpp` (NEW)
- `firmware/common/LedMatrix8x8.h` (NEW)
- `firmware/common/LedMatrix8x8.cpp` (NEW)
- `firmware/common/OtaSupport.h` (NEW)
- `firmware/common/OtaSupport.cpp` (NEW)
- `firmware/common/BleUtils.h` (NEW)
- `firmware/common/BleUtils.cpp` (NEW)
- `firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino` (REFACTORED)
- `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino` (IN PROGRESS)

## Remaining Work
1. Complete Tag sketch UWB refactoring
2. Complete Tag sketch OTA refactoring
3. Complete Tag sketch BLE refactoring
4. Create firmware/common/README.md
5. Update sketch READMEs to reference common modules
