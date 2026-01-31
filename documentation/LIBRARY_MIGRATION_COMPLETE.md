# Library Migration Complete

**Date:** 2026-01-11

## Summary

Successfully converted common modules from `firmware/common/` to an Arduino library structure at `libraries/SprintBeaconCommon/`, eliminating all direct `.cpp` includes from sketches.

## Changes Made

### 1. Library Structure Created

**New location:** `libraries/SprintBeaconCommon/`

- `library.properties` - Arduino library metadata
- `src/` - All source files:
  - `UwbReyax.h` / `.cpp`
  - `LedMatrix8x8.h` / `.cpp`
  - `OtaSupport.h` / `.cpp`
  - `BleUtils.h` / `.cpp`
  - `SBLog.h` / `.cpp` / `SBLogPage.h`
  - `Diag.h` (NEW - unified debug facade)
  - `secrets.h` (template)

### 2. Unified Debug Facade (Diag.h)

**New file:** `libraries/SprintBeaconCommon/src/Diag.h`

Provides consistent macros:
- `DIAGD(tag, fmt, ...)` - Debug level
- `DIAGI(tag, fmt, ...)` - Info level
- `DIAGW(tag, fmt, ...)` - Warn level
- `DIAGE(tag, fmt, ...)` - Error level

Routes based on `DEBUG_MODE`:
- `0` = no-op
- `1` = Serial output
- `2` = SBLog web output
- Supports `DIAG_VISUAL_ONLY` mode (Tag)

### 3. Sketch Updates

#### Anchor Sketch (`FinishBeaconAnchorUWB.ino`)
- ✅ Removed all `.cpp` includes
- ✅ Updated includes to library style: `#include <SprintBeaconCommon/Module.h>`
- ✅ Replaced `dbgD/I/W/E` with `DIAGD/I/W/E`
- ✅ Added `TAG_EXPIRE_MS` option (default 0 = disabled)
- ✅ Tag expiry logic added to `pollUWB()` (only active if `TAG_EXPIRE_MS > 0`)

#### Tag Sketch (`StartSplitBeaconTagUWB.ino`)
- ✅ Removed all `.cpp` includes
- ✅ Updated includes to library style: `#include <SprintBeaconCommon/Module.h>`
- ✅ Replaced `DBG()` with `DIAGI("DBG", ...)` (backward compatibility macro)
- ✅ Removed duplicate "[START] Re-armed" log

### 4. Logic Fixes

#### Tag: Duplicate Re-armed Log Removed
- **Location:** `loop()` function
- **Change:** Removed the duplicate log that printed when `(startArmed && prevStartTriggered)`
- **Reason:** Re-arming is already logged when it actually happens

#### Anchor: Tag Expiry Option Added
- **Location:** `pollUWB()` function
- **Constant:** `TAG_EXPIRE_MS` (default: 0 = disabled)
- **Behavior:** If `TAG_EXPIRE_MS > 0`, tags inactive for that duration are automatically removed
- **Default:** 0 (disabled) - behavior remains identical to before

## Files Modified

### Created
- `libraries/SprintBeaconCommon/library.properties`
- `libraries/SprintBeaconCommon/src/Diag.h`
- All common modules moved to `libraries/SprintBeaconCommon/src/`

### Modified
- `firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino`
  - Updated includes (removed .cpp, changed to library style)
  - Replaced debug macros with Diag.h macros
  - Added tag expiry option
  
- `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`
  - Updated includes (removed .cpp, changed to library style)
  - Replaced DBG() with DIAG macros
  - Removed duplicate re-armed log

## Build Verification

### Requirements
1. Library must be in `libraries/SprintBeaconCommon/` (Arduino IDE will find it automatically)
2. User must create `libraries/SprintBeaconCommon/src/secrets.h` with WiFi credentials
3. All `.cpp` files compile normally (no forced includes needed)

### Expected Behavior
- ✅ No `.cpp` includes in sketches
- ✅ No duplicate symbol errors
- ✅ All includes use library style (`<SprintBeaconCommon/Module.h>`)
- ✅ Runtime behavior identical to pre-migration
- ✅ Tag expiry disabled by default (TAG_EXPIRE_MS=0)

## Migration Checklist

- [x] Create library structure
- [x] Move all common modules to library
- [x] Create Diag.h unified facade
- [x] Update Anchor sketch includes
- [x] Update Tag sketch includes
- [x] Replace all debug macros
- [x] Remove duplicate Tag log
- [x] Add tag expiry option (disabled)
- [x] Remove all .cpp includes
- [x] Verify library.properties

## Notes

- `secrets.h` is a template - users must create their own with WiFi credentials
- Library uses relative includes within `src/` (e.g., `#include "SBLog.h"`)
- Sketches use library-style includes (e.g., `#include <SprintBeaconCommon/SBLog.h>`)
- Arduino IDE will automatically compile all `.cpp` files in `src/` directory
- No changes to wire protocols, UUIDs, or external behavior
