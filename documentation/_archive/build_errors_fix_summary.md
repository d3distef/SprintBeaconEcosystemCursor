# Build Errors Fix Summary

**⚠️ HISTORICAL DOCUMENT**
This file describes a previous architecture and does NOT reflect the current codebase.
Kept for reference only.
Last active relevance: 2026-01-02

---

**Date**: 2026-01-02

## Issues Fixed

### A) FastLED Pin Switching Error
**Problem**: `CLEDController` has no member `setPin` in `LED.h`

**Solution**: Use compile-time pin definition via `SB_LED_PIN` macro. Sketches define the pin before including `LED.h`.

**Files Changed**:
- `firmware/common/LED.h` - Removed `setPin()` call, use compile-time template
- `firmware/anchor/anchor.ino` - Added `#define SB_LED_PIN PIN_LEDS` before including LED.h
- `firmware/tag/tag.ino` - Added `#define SB_LED_PIN PIN_WS2812` before including LED.h

### B) NimBLE Callback Override Mismatch
**Problem**: Duplicate `onConnect`/`onDisconnect`/`onWrite` methods with incorrect override annotations

**Solution**: Removed duplicate overloads, kept only the correct signatures for ESP32 Arduino core 3.3.0:
- `onConnect(NimBLEServer* s, ble_gap_conn_desc* desc)` - single override
- `onDisconnect(NimBLEServer* s)` - single override  
- `onWrite(NimBLECharacteristic* c, NimBLEConnInfo&)` - single override

**Files Changed**:
- `firmware/anchor/anchor.ino` - Fixed SvrCB and CtrlCB classes
- `firmware/tag/tag.ino` - Fixed SvrCB, NetworkCfgCB, and CtrlCB classes

### C) WebLog Log Level Macro Error
**Problem**: `SB_LOG_INFO` not declared; macro expansion failures

**Solution**: Changed `SB_LOG_LEVEL` from `SB_LOG_INFO` to numeric value `2` (INFO level)

**Files Changed**:
- `firmware/common/WebLog.h` - Changed `#define SB_LOG_LEVEL SB_LOG_INFO` to `#define SB_LOG_LEVEL 2`

### D) Duplicate Globals + Missing Function Symbols
**Problem**: 
- `g_lastUwbRx` and `g_lastBleNotify` defined twice in anchor.ino
- `sendAT` not declared (should be `uwbSendAT`)

**Solution**: 
- Removed duplicate definitions (kept single definition)
- Changed `sendAT` to `uwbSendAT` from UWBHelpers.h

**Files Changed**:
- `firmware/anchor/anchor.ino` - Removed duplicate globals, fixed sendAT call

### E) Syntax Damage / Misplaced Code Blocks
**Problem**: Extra closing brace and duplicate `startBLE()` call in setup()

**Solution**: Removed extra brace and duplicate call

**Files Changed**:
- `firmware/anchor/anchor.ino` - Fixed setup() structure

### F) PowerState Enum Mismatch
**Problem**: Local `PowerState` enum mixed with `SbPowerState` from DevicePower.h

**Solution**: Removed local `PowerState` enum, use `SbPowerState` everywhere

**Files Changed**:
- `firmware/anchor/anchor.ino` - Removed local PowerState enum, changed all references to SbPowerState

## Patch Diffs

[Content continues as in original file...]
