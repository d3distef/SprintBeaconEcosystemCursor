# Sprint Timer — ANCHOR BEACON (Finish Gate) — ESP32‑S3 Zero/Mini (Firmware v2.0)

**Last verified:** 2026-01-11 (against FinishBeaconAnchorUWB.ino)

This sketch implements the **ANCHOR BEACON** (finish gate) for a sprint timing system. It receives start events from Tag beacons over **REYAX UWB (UART AT commands)** and uses a **VL53L1X Time‑of‑Flight (TOF)** sensor to detect when a runner crosses the finish line. It calculates sprint times and exposes live status over **BLE** to the Android mobile app.

> **Source of truth:** the code in this sketch (`FinishBeaconAnchorUWB.ino`).

---

## Features

- **Finish detection (TOF):** establishes a baseline distance and triggers when the distance drops by a threshold for N consecutive frames.
- **UWB start event receiving:** receives 4-character ASCII payloads from Tag beacons via `+ANCHOR_RCV` lines.
- **BLE status/control:** mobile app connects to read live timing data and send control commands (arm/disarm, mode selection).
- **LED feedback:** 8×8 WS2812 animations for standby, armed, running, finished, OTA.
- **OTA updates:** ArduinoOTA over Wi‑Fi.
- **Debug logging:** SBLog web-based logging system (DEBUG_MODE=2) or Serial (DEBUG_MODE=1).

---

## Hardware

- **MCU:** ESP32‑S3 Zero / Mini
- **TOF sensor:** VL53L1X (I2C)
- **UWB module:** REYAX UWB module (UART, AT commands)
- **LEDs:** WS2812 8×8 matrix (64 LEDs)
- **Button:** momentary, active‑low, used for OTA entry

### Pinout (as defined in the sketch)

| Function | Pin |
|---|---:|
| WS2812 Data | `PIN_LEDS = 6` |
| OTA Button (active‑low) | `PIN_BTN = 8` |
| I2C SDA | `I2C_SDA = 10` |
| I2C SCL | `I2C_SCL = 11` |
| UWB RX (ESP32 RX) | `UWB_RX = 44` |
| UWB TX (ESP32 TX) | `UWB_TX = 43` |
| UWB Baud | `115200` |

> If you're using a different ESP32‑S3 board variant, confirm these pins match your board's pin mapping.

---

## Communication Architecture

- **BLE:** primary phone integration
  - Anchor advertises via BLE (service UUID `b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0a1`).
  - App reads status JSON, range (cm), and sprint time (ms).
  - App writes control commands (arm/disarm, mode selection).
- **UWB:** all timing data from Tag beacons
  - Receives `+ANCHOR_RCV=<tagAddr>,<len>,<data>,<distance>` lines.
  - Parses 4-character ASCII start age field from `<data>`.
  - Uses `<distance>` field for UWB range measurement.
- **OTA:** Wi‑Fi is used only during OTA mode.

---

## Key Subsystems

### UWB
- Receives Tag telemetry via REYAX module UART AT commands.
- Parses `+ANCHOR_RCV` lines to extract tag address, payload (start age), and distance.
- Tracks multiple tags in `tags[]` array (currently supports up to 4 tags).

### TOF (Time-of-Flight Sensor)
- VL53L1X sensor for finish line detection.
- Baseline tracking: establishes "empty lane" distance.
- Drop detection: triggers finish when distance drops by threshold for N consecutive frames.
- Detection parameters: `BASELINE_MAX_CM=183`, `MIN_DROP_CM=10`, `BELOW_CONSEC_REQUIRED=2`.

### BLE
- NimBLE server with 4 characteristics:
  - **STATUS JSON** (READ/NOTIFY): extensible JSON with phase, power_state, have_start, finish, tof_cm, uwb_cm, sprint_ms, start_mode, tags[].
  - **CONTROL JSON** (WRITE): commands like `{"arm":1}`, `{"mode":"auto"}`, `{"mode":"tag"}`.
  - **RANGE** (READ/NOTIFY): uint16 ToF distance in cm.
  - **SPRINT** (READ/NOTIFY): uint32 sprint time in ms.

### LEDs
- FastLED library for WS2812 8×8 matrix (64 LEDs).
- Animations: `ledsStandby()`, `ledsFire()` (armed), `ledsGreenWaves()` (running), `ledsFinished()`, `ledsOTAPulse()`.

### SBLog (Debug Logging)
- Web-based logging system (when `DEBUG_MODE==2`).
- Serial logging (when `DEBUG_MODE==1`).
- Logs available at `http://<device-ip>/log` (web mode) or Serial monitor (serial mode).

---

## Key States and Phases

### Power States
- **AWAKE_STANDBY**: Idle, ready for arm command or Tag start.
- **AWAKE_RUNNING**: Sprint in progress.
- **OTA_MODE**: Firmware update in progress (WiFi + OTA handler active).

### Phase Machine
- **STANDBY**: Idle, waiting for arm command or Tag start.
- **ARMED**: App requested run (AUTO_START mode), random delay underway (2-5 seconds).
- **COUNTDOWN**: (Uses same target as ARMED in current implementation.)
- **RUNNING**: Sprint in progress (waiting for finish detection).
- **FINISHED**: Sprint completed (show result briefly, then return to STANDBY).

### Start Modes
- **AUTO_START**: Start time is moment random delay ends on Anchor (reaction time testing).
- **TAG_START**: Start time is received from Tag over UWB (full sprint timing).

---

## UWB Payload Format

Tag transmits a 4-character ASCII payload:
- `"0000"`..`"9999"` = start age in milliseconds (clamped to 9.999s).
- `"-001"` = no start event detected (sentinel value).

Example:
```
0042  (42ms since start)
-001  (no start)
```

> See `documentation/protocol.yaml` for authoritative protocol definitions.

---

## LED States

| Phase/Power State | Animation | Color |
|---|---|---|
| `STANDBY` | Rotating row | Blue |
| `ARMED` | Fire effect | Orange/Red |
| `RUNNING` | Green waves | Green |
| `FINISHED` | Brief flash | White |
| `OTA_MODE` | Purple pulse | Purple |

---

## Build / Flash

1. Install Arduino IDE (or PlatformIO).
2. Select an ESP32‑S3 compatible board profile for your specific module (Zero/Mini).
3. Install required libraries:
   - **FastLED**
   - **NimBLE-Arduino** (NimBLEDevice)
   - **SparkFun VL53L1X** (SparkFun_VL53L1X)
   - **WebSockets** (by Markus Sattler) - Required when DEBUG_MODE==2 for SBLog
4. Create `secrets.h` in `firmware/common/`:
   ```cpp
   #pragma once
   #define WIFI_SSID "your_ssid"
   #define WIFI_PASS "your_password"
   ```
   > Note: The sketch includes `../common/secrets.h`, so create it in the `firmware/common/` directory.
5. **Common modules:** This sketch uses shared modules from `firmware/common/`:
   - `UwbReyax` - UWB/REYAX communication
   - `LedMatrix8x8` - LED animations
   - `OtaSupport` - OTA updates
   - `BleUtils` - BLE helpers
   See `firmware/common/README.md` for details.
6. Compile and upload.

---

## Configuration

### DEBUG_MODE
At the top of the file:
```cpp
#define DEBUG_MODE 2  // 0=off, 1=Serial, 2=Web (SBLog)
```

- `0`: No debug output (production mode).
- `1`: Serial debugging ON, Web debugging OFF.
- `2`: Serial debugging OFF, Web debugging ON (logs at `http://<device-ip>/log`).

### DEBUG_FIXED_UWB
```cpp
static const bool DEBUG_FIXED_UWB = true;
```

- `true`: Uses hard-coded debug addresses/network (`ANCH0001`, `REYAX123`).
- `false`: Would derive Anchor UWB address from MAC (not fully implemented).

---

## File Map (Key Functions)

- **LED animations:** `ledsStandby()`, `ledsFire()`, `ledsGreenWaves()`, `ledsFinished()`, `ledsOTAPulse()`
- **BLE:** `startBLE()`, `updateBLEStatus()`, callbacks `SvrCB`, `CtrlCB`
- **UWB:** `sendAT()`, `uwbSync()`, `initUWB()`, `parseAnchorRcv()`, `pollUWB()`
- **TOF:** `tof.begin()`, `tof.startRanging()`, `tof.getDistance()`, finish detection logic
- **OTA:** `startWiFiForOTA()`
- **Main control:** `setup()`, `loop()`, `enterPhase()`

---

## Protocol Documentation

- **BLE UUIDs and formats:** `documentation/protocol.yaml`
- **UWB packet format:** `documentation/protocol.yaml`
- **System architecture:** `documentation/architecture.md`
- **Data flow map:** `documentation/dataflow.md`

---

## Current Limitations / Known Gaps

- **Deep sleep not implemented:** Device stays awake continuously.
- **Multiple tag tracking:** Code supports up to 4 tags, but only basic tracking is implemented.
