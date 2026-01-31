# PASS 1: Codebase Inventory & Documentation Drift Report

**Generated:** 2026-01-XX  
**Source of Truth:** 
- `firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino`
- `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`

---

## 1. MAJOR SUBSYSTEMS (from .ino files)

### Tag Beacon (`StartSplitBeaconTagUWB.ino`)
**Subsystems:**
- **TOF Detection**: VL53L1X sensor (I2C), baseline tracking, drop detection with debouncing
- **UWB Communication**: REYAX module (UART AT commands), sends 4-char ASCII start age field every ~300ms
- **BLE Pairing**: NimBLE server, advertises UWB address, receives network config, stores in NVS
- **LED Display**: FastLED 8x8 matrix, animations for standby/running/pairing/OTA
- **OTA Updates**: ArduinoOTA over WiFi (button-triggered)
- **Logging/Debug**: SBLog system (DEBUG_MODE: 0=none, 1=Serial, 2=Web)

**Key Flows:**
1. **Start Detection**: TOF baseline → drop detection → consecutive frames → trigger start → send via UWB
2. **Pairing**: BLE advertise → app reads UWB address → app writes network config → save NVS → configure UWB
3. **UWB TX**: Every 300ms when paired, sends `AT+TAG_SEND=4,<ageStr>` where ageStr is "0000"-"9999" or "-001"

**Dependencies:**
- `../common/secrets.h` (WIFI_SSID, WIFI_PASS)
- `../common/SBLog.h`, `../common/SBLogPage.h`, `../common/SBLog.cpp` (when DEBUG_MODE==2)
- Libraries: FastLED, NimBLE, SparkFun_VL53L1X, WebServer, WebSocketsServer (for SBLog)

### Anchor Beacon (`FinishBeaconAnchorUWB.ino`)
**Subsystems:**
- **TOF Detection**: VL53L1X sensor (I2C), finish line detection with drop threshold
- **UWB Communication**: REYAX module (UART AT commands), receives Tag packets, parses +ANCHOR_RCV lines
- **BLE Server**: NimBLE peripheral, exposes STATUS/CONTROL/RANGE/SPRINT characteristics to Android app
- **Phase Machine**: STANDBY → ARMED → COUNTDOWN → RUNNING → FINISHED (AUTO_START mode) or STANDBY → RUNNING (TAG_START mode)
- **LED Display**: FastLED 8x8 matrix, animations for standby/fire/green waves/rainbow/OTA
- **OTA Updates**: ArduinoOTA over WiFi (button-triggered)
- **Logging/Debug**: SBLog system (DEBUG_MODE: 0=none, 1=Serial, 2=Web)

**Key Flows:**
1. **UWB RX**: Parse `+ANCHOR_RCV=<tagAddr>,<len>,<data>,<distance>` → extract 4-char start age → update TagInfo → trigger start if valid
2. **Finish Detection**: TOF baseline → drop detection → consecutive frames → calculate sprint time → notify BLE
3. **BLE Status**: Every 300ms, build JSON status with phase/power_state/have_start/finish/tof_cm/uwb_cm/uptime/sprint_ms/start_mode/tags array

**Dependencies:**
- `../common/secrets.h` (WIFI_SSID, WIFI_PASS)
- `../common/SBLog.h`, `../common/SBLogPage.h`, `../common/SBLog.cpp` (when DEBUG_MODE==2)
- Libraries: FastLED, NimBLE, SparkFun_VL53L1X, WebServer, WebSocketsServer (for SBLog)

---

## 2. REPO MAP

```
Sprint Beacon/
│
├── firmware/
│   ├── common/
│   │   ├── SBLog.h          ✅ EXISTS - Web logging system
│   │   ├── SBLog.cpp        ✅ EXISTS - Web logging implementation
│   │   ├── SBLogPage.h      ✅ EXISTS - Web UI HTML
│   │   └── secrets.h        ✅ EXISTS - WiFi credentials (local-only)
│   │
│   ├── FinishBeaconAnchorUWB/
│   │   └── FinishBeaconAnchorUWB.ino  ✅ EXISTS - Anchor firmware
│   │
│   └── StartSplitBeaconTagUWB/
│       ├── StartSplitBeaconTagUWB.ino ✅ EXISTS - Tag firmware
│       └── README.md                  ✅ EXISTS - Tag documentation
│
├── documentation/
│   ├── protocol.yaml         ✅ EXISTS - Protocol definitions
│   ├── architecture.md       ✅ EXISTS - System architecture
│   ├── dataflow.md           ✅ EXISTS - Data flow table
│   ├── change_playbook.md    ✅ EXISTS - Change workflow
│   ├── ai_checklist.md       ✅ EXISTS - AI agent checklist
│   ├── agent_instructions.md ✅ EXISTS - Agent rules
│   └── [various historical docs] - See drift section
│
├── mobile app/
│   └── MVPBLE-main/          ✅ EXISTS - Android app (Kotlin/Compose)
│
├── hardware/                 ✅ EXISTS - PCB designs
├── 3d models/                ✅ EXISTS - Enclosure designs
├── tests/                    ✅ EXISTS - Test sketches
├── tools/                    ✅ EXISTS - Development tools
│
└── README.md                 ✅ EXISTS - Top-level README
```

**Folder Purposes:**
- `firmware/` - ESP32-S3 Arduino sketches (Tag + Anchor + shared headers)
- `firmware/common/` - Shared code (SBLog system, secrets)
- `firmware/FinishBeaconAnchorUWB/` - Anchor (finish gate) firmware
- `firmware/StartSplitBeaconTagUWB/` - Tag (start gate) firmware
- `documentation/` - System documentation, protocol specs, architecture
- `mobile app/` - Android app (Kotlin + Jetpack Compose)
- `hardware/` - PCB designs (KiCad/EasyEDA)
- `3d models/` - Enclosure designs
- `tests/` - Test/development sketches
- `tools/` - Development utilities

---

## 3. DOCUMENTATION DRIFT

### ❌ **CRITICAL: Path Mismatches**

**Docs reference non-existent paths:**
- `firmware/tag/tag.ino` → **ACTUAL:** `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`
- `firmware/anchor/anchor.ino` → **ACTUAL:** `firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino`
- `firmware/tag/` → **ACTUAL:** `firmware/StartSplitBeaconTagUWB/`
- `firmware/anchor/` → **ACTUAL:** `firmware/FinishBeaconAnchorUWB/`

**Affected files:**
- `README.md` (lines 28-32)
- `documentation/protocol.yaml` (line 55)
- `documentation/build_errors_fix_summary.md` (multiple references)
- `documentation/weblog_*.md` (multiple references)
- `documentation/power_removal_and_features_summary.md` (multiple references)
- `documentation/header_split_analysis.md` (multiple references)

### ❌ **CRITICAL: Non-Existent Header Files**

**Docs reference headers that DO NOT EXIST:**
- `firmware/common/LED.h` - **ACTUAL:** LED code is inline in .ino files
- `firmware/common/UWBProtocol.h` - **ACTUAL:** UWB code is inline in .ino files
- `firmware/common/BLESetup.h` - **ACTUAL:** BLE code is inline in .ino files
- `firmware/common/TOFHelpers.h` - **ACTUAL:** TOF code is inline in .ino files
- `firmware/common/DevicePower.h` - **ACTUAL:** Power code is inline in .ino files
- `firmware/common/OTAHelpers.h` - **ACTUAL:** OTA code is inline in .ino files
- `firmware/common/UWBHelpers.h` - **ACTUAL:** UWB code is inline in .ino files
- `firmware/common/Power.h` - **ACTUAL:** Power code is inline in .ino files
- `firmware/common/BLEDefs.h` - **ACTUAL:** BLE UUIDs are #define in .ino files
- `firmware/common/BleDebug.h` - **ACTUAL:** Does not exist
- `firmware/common/WebLog.h` - **ACTUAL:** Uses `SBLog.h` instead
- `firmware/common/WebLog.cpp` - **ACTUAL:** Uses `SBLog.cpp` instead
- `firmware/common/WebLogPage.h` - **ACTUAL:** Uses `SBLogPage.h` instead

**Affected files:**
- `documentation/header_split_analysis.md` (entire file describes non-existent structure)
- `documentation/weblog_*.md` (references WebLog instead of SBLog)
- `documentation/build_errors_fix_summary.md` (references LED.h, etc.)
- `documentation/power_removal_and_features_summary.md` (references multiple headers)

### ❌ **Protocol Format Mismatch**

**README.md (lines 88-105)** shows UWB payload as:
```
BBTTTT
```
Where `BB` = battery percent (2 bytes)

**ACTUAL (from code):**
- Tag sends only 4 ASCII characters: start age field ("0000"-"9999" or "-001")
- Battery field was removed (protocol.yaml v0.2 notes this)
- **protocol.yaml is CORRECT** - README.md is outdated

### ❌ **Architecture.md Power Management**

**architecture.md (lines 24-33)** describes:
- Deep sleep policy with grace windows
- ToF activity state machine (OFF when unarmed)
- Battery/charging/rail control (removed in v0.2)

**ACTUAL (from code):**
- No deep sleep implementation (button press logs "sleep" but doesn't sleep)
- ToF sensor always ON (no state machine to turn it off)
- No battery/charging code exists
- **power_removal_and_features_summary.md** correctly notes removal, but architecture.md still describes it

### ❌ **Dataflow.md References Battery**

**dataflow.md (line 5)** shows `battery_percent` in UWB packet and dataflow

**ACTUAL:** Battery was removed in v0.2 (protocol.yaml confirms)

### ❌ **Logging System Mismatch**

**Multiple docs reference "WebLog" system:**
- `documentation/weblog_*.md` files describe WebLog.h/cpp
- `documentation/weblog_implementation.md` describes ESPAsyncWebServer-based system

**ACTUAL:**
- Code uses `SBLog.h` / `SBLog.cpp` / `SBLogPage.h`
- Uses `WebServer.h` + `WebSocketsServer.h` (not ESPAsyncWebServer)
- Different API and implementation

### ⚠️ **Minor: BLE Characteristic UUIDs**

**protocol.yaml** lists:
- `control_json` UUID: `b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0c3`

**ACTUAL (from Anchor code):**
- `UUID_CHAR_CONTROL`: `"b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0c3"` ✅ MATCHES

**ACTUAL (from Tag code):**
- Tag has additional characteristics not in protocol.yaml:
  - `BLE_UWB_INFO_UUID`: `"b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0c6"` (READ - advertises UWB address)
  - `BLE_NETWORK_CFG_UUID`: `"b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0c7"` (WRITE - receives Anchor config)

**protocol.yaml should document Tag BLE characteristics for pairing**

---

## 4. SUMMARY OF DRIFT

**High Priority:**
1. ✅ Path corrections needed: `firmware/tag/` → `firmware/StartSplitBeaconTagUWB/`
2. ✅ Path corrections needed: `firmware/anchor/` → `firmware/FinishBeaconAnchorUWB/`
3. ✅ Remove references to non-existent header files (LED.h, UWBProtocol.h, etc.)
4. ✅ Update README.md UWB format (remove battery field)
5. ✅ Update architecture.md (remove power management features)
6. ✅ Update dataflow.md (remove battery_percent)
7. ✅ Update protocol.yaml (add Tag BLE characteristics)

**Medium Priority:**
8. ⚠️ Update weblog docs to reference SBLog instead
9. ⚠️ Mark historical docs (build_errors_fix_summary.md, header_split_analysis.md) as historical/outdated

**Low Priority:**
10. ℹ️ Tag README.md is mostly accurate but could reference actual file paths

---

**Next Step:** Proceed to PASS 2 to update documentation files.
