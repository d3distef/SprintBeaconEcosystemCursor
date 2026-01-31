# Library Migration Patch Summary

**Date:** 2026-01-11

## Files Created

### Library Structure
```
libraries/SprintBeaconCommon/
├── library.properties
└── src/
    ├── UwbReyax.h
    ├── UwbReyax.cpp
    ├── LedMatrix8x8.h
    ├── LedMatrix8x8.cpp
    ├── OtaSupport.h
    ├── OtaSupport.cpp
    ├── BleUtils.h
    ├── BleUtils.cpp
    ├── SBLog.h
    ├── SBLog.cpp
    ├── SBLogPage.h
    ├── Diag.h (NEW)
    └── secrets.h (template)
```

## Files Modified

### Anchor Sketch
**File:** `firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino`

**Changes:**
1. **Includes updated:**
   ```cpp
   // OLD:
   #include "../common/UwbReyax.h"
   #include "../common/UwbReyax.cpp"  // Force compilation
   
   // NEW:
   #include <SprintBeaconCommon/UwbReyax.h>
   #include <SprintBeaconCommon/LedMatrix8x8.h>
   #include <SprintBeaconCommon/OtaSupport.h>
   #include <SprintBeaconCommon/BleUtils.h>
   #include <SprintBeaconCommon/Diag.h>
   #include <SprintBeaconCommon/SBLog.h>
   #include <SprintBeaconCommon/SBLogPage.h>
   ```

2. **Debug macros replaced:**
   - `dbgD()` → `DIAGD()`
   - `dbgI()` → `DIAGI()`
   - `dbgW()` → `DIAGW()`
   - `dbgE()` → `DIAGE()`

3. **Tag expiry option added:**
   ```cpp
   #define TAG_EXPIRE_MS 0  // 0 = disabled (default)
   ```
   - Logic added to `pollUWB()` (only active if `TAG_EXPIRE_MS > 0`)

### Tag Sketch
**File:** `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`

**Changes:**
1. **Includes updated:** (same pattern as Anchor)

2. **Debug macros replaced:**
   - `DBG(...)` → `DIAGI("DBG", ...)` (backward compatibility macro)
   - All `DBG()` calls now use unified Diag.h macros

3. **Duplicate log removed:**
   - Removed `if (startArmed && prevStartTriggered) { DBG("[START] Re-armed\n"); }`
   - Re-arming is already logged when it happens

## Behavior Changes

### None (Identical Runtime)
- All wire protocols unchanged
- BLE UUIDs unchanged
- UWB AT commands unchanged
- TOF thresholds/logic unchanged
- LED animations identical

### New Options (Disabled by Default)
- **Tag expiry:** `TAG_EXPIRE_MS` (default: 0 = disabled)
  - If set to > 0, tags inactive for that duration are removed
  - Default behavior (0) is identical to before

### Bug Fixes
- **Tag:** Removed duplicate "[START] Re-armed" log

## Build Requirements

1. **Library location:** `libraries/SprintBeaconCommon/` (Arduino IDE auto-discovers)
2. **User must create:** `libraries/SprintBeaconCommon/src/secrets.h` with WiFi credentials
3. **No .cpp includes:** All removed from sketches
4. **Arduino compiles normally:** All `.cpp` files in `src/` compile automatically

## Verification

- ✅ No `.cpp` includes in sketches
- ✅ All includes use library style
- ✅ No duplicate symbol errors expected
- ✅ Runtime behavior identical (TAG_EXPIRE_MS=0)
- ✅ Tag duplicate log removed
- ✅ Unified Diag.h macros in use
