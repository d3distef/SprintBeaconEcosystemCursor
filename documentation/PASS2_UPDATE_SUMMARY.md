# PASS 2: Documentation Update Summary

**Date:** 2026-01-XX  
**Source of Truth:** 
- `firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino`
- `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`

---

## Files Modified

1. ✅ `README.md` - Fixed paths, UWB format, BLE interface
2. ✅ `documentation/protocol.yaml` - Fixed source path, added Tag BLE characteristics
3. ✅ `documentation/architecture.md` - Removed power management, added power states/phase machine
4. ✅ `documentation/dataflow.md` - Removed battery_percent, updated to match current format
5. ✅ `firmware/StartSplitBeaconTagUWB/README.md` - Added verification note, updated library list
6. ✅ `documentation/change_playbook.md` - Added file paths
7. ✅ `documentation/ai_checklist.md` - Added file paths and function names
8. ✅ `documentation/agent_instructions.md` - Already updated (verified)

---

## Diff-Style Summary Per File

### 1. `README.md`
**Changes:**
- ✅ Fixed repository structure paths:
  - `firmware/anchor/` → `firmware/FinishBeaconAnchorUWB/`
  - `firmware/tag/` → `firmware/StartSplitBeaconTagUWB/`
- ✅ Updated common/ description to list actual files (SBLog.*, secrets.h)
- ✅ Removed battery field from Tag description
- ✅ Fixed UWB payload format:
  - Removed `BB` (battery) field
  - Updated to show only 4-char start age field
  - Added note about v0.2 removal
- ✅ Expanded BLE interface section to include Tag pairing characteristics

### 2. `documentation/protocol.yaml`
**Changes:**
- ✅ Added `last_verified` timestamp
- ✅ Fixed source path: `firmware/tag/tag.ino` → `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`
- ✅ Split BLE characteristics into `anchor_characteristics` and `tag_characteristics` sections
- ✅ Added Tag BLE characteristics:
  - `uwb_info` (UUID 0c6) - READ, advertises Tag's UWB address
  - `network_cfg` (UUID 0c7) - WRITE, receives Anchor network config
  - Updated `control_json` examples for Tag (pairing mode, unpair)
- ✅ Added Anchor control examples (mode selection)

### 3. `documentation/architecture.md`
**Changes:**
- ✅ Added `last_verified` timestamp
- ✅ Removed entire "Power Management" section (deep sleep policy, ToF state machine, battery/charging)
- ✅ Added "Power States" section documenting actual states:
  - Anchor: AWAKE_STANDBY, AWAKE_RUNNING, OTA_MODE
  - Tag: AWAKE_STANDBY, AWAKE_RUNNING, PAIRING_MODE, OTA_MODE
- ✅ Added "Anchor Phase Machine" section (STANDBY/ARMED/COUNTDOWN/RUNNING/FINISHED)
- ✅ Added "Start Modes" section (AUTO_START vs TAG_START)

### 4. `documentation/dataflow.md`
**Changes:**
- ✅ Added `last_verified` timestamp
- ✅ Removed `battery_percent` row (field was removed in v0.2)
- ✅ Updated `start_age_field` description to match actual format (4 ASCII chars, not bytes[2..5])
- ✅ Updated `uwb_distance_cm` to note it comes from +ANCHOR_RCV distance field, not payload
- ✅ Added new rows:
  - `tof_cm` (Anchor ToF sensor)
  - `phase` (Anchor state machine)
  - `start_mode` (Anchor config)
- ✅ Updated field descriptions to match actual BLE JSON structure

### 5. `firmware/StartSplitBeaconTagUWB/README.md`
**Changes:**
- ✅ Added `last_verified` timestamp
- ✅ Updated source of truth note to reference actual filename
- ✅ Added SBLog debug logging to features list
- ✅ Fixed `secrets.h` path (should be in `firmware/common/`, not sketch folder)
- ✅ Added WebSockets library requirement (needed for DEBUG_MODE==2)

### 6. `documentation/change_playbook.md`
**Changes:**
- ✅ Added `last_verified` timestamp
- ✅ Updated acceptance criteria to reference actual file paths:
  - Tag: `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`
  - Anchor: `firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino`
  - Android: `mobile app/MVPBLE-main/`

### 7. `documentation/ai_checklist.md`
**Changes:**
- ✅ Added `last_verified` timestamp
- ✅ Added actual file paths to each step
- ✅ Added specific function names (pollUWB, parseAnchorRcv, loop)
- ✅ Updated Android path to `mobile app/MVPBLE-main/`

### 8. `documentation/agent_instructions.md`
**Status:** Already updated (contains verification note and correct paths)

---

## Remaining Ambiguities / TODOs

### ⚠️ Historical Documentation Files (Not Updated)
These files contain outdated information but are kept for historical reference:
- `documentation/build_errors_fix_summary.md` - References non-existent header files (LED.h, etc.)
- `documentation/header_split_analysis.md` - Entirely describes non-existent modular header structure
- `documentation/weblog_*.md` - References WebLog system instead of SBLog
- `documentation/power_removal_and_features_summary.md` - Historical record of power management removal

**Recommendation:** Add header notes to these files indicating they are historical/outdated, or move to `documentation/archive/` folder.

### ⚠️ Anchor README Missing
- No README.md exists in `firmware/FinishBeaconAnchorUWB/`
- **TODO:** Consider creating one similar to Tag README for consistency

### ⚠️ Android App Path
- Documentation references `mobile app/MVPBLE-main/` but actual structure may differ
- **Verified:** Path exists, but specific file locations (MainActivity.kt, HistoryScreen.kt) not verified in this pass

### ⚠️ Protocol Version Date
- `protocol.yaml` has `last_updated: 2026-01-02` but `last_verified` uses placeholder date
- **TODO:** Update `last_verified` date to actual verification date

### ℹ️ UWB Module Documentation
- Code references "REYAX UWB module" but exact model/part number not specified in docs
- PDF files exist: `AT_Command_RYUW122.pdf`, `RYUW122_Lite.pdf`
- **Note:** This is informational, not an error

### ℹ️ Secrets.h Location
- All docs correctly reference `firmware/common/secrets.h`
- File exists but is local-only (not committed)
- **Status:** Correctly documented

---

## Verification Status

✅ **Core Documentation Updated:**
- README.md - Matches current structure
- protocol.yaml - Matches current code
- architecture.md - Matches current code
- dataflow.md - Matches current code

✅ **Workflow Documentation Updated:**
- change_playbook.md - References correct paths
- ai_checklist.md - References correct paths and functions
- agent_instructions.md - Already correct

✅ **Firmware Documentation Updated:**
- Tag README.md - Updated with correct paths and libraries

⚠️ **Historical Docs (Not Updated):**
- Multiple docs reference old structure (kept for historical reference)

---

## Next Steps (Optional)

1. Add "HISTORICAL" header to outdated docs or move to archive/
2. Create Anchor README.md for consistency
3. Verify Android app file locations match documentation references
4. Update `last_verified` dates with actual verification date
