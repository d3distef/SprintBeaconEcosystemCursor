# Sprint Timer — TAG BEACON (Start Gate) — ESP32‑S3 Zero/Mini (Firmware v2.0)

**Last verified:** 2026-01-11 (against StartSplitBeaconTagUWB.ino)

This sketch implements the **TAG BEACON** (start gate) for a sprint timing system. A **VL53L1X Time‑of‑Flight (TOF)** sensor detects a runner crossing the start line and the Tag sends a start event to a paired **Anchor** over **REYAX UWB (UART AT commands)**. **BLE** is used **only** for pairing/configuration. **OTA** is supported for firmware updates.

> **Source of truth:** the code in this sketch (`StartSplitBeaconTagUWB.ino`). Some higher-level "intended" behavior mentioned in banner comments is not fully implemented yet (see "Current limitations" below).

---

## Features

- **Start detection (TOF):** establishes a baseline distance and triggers when the distance drops by a threshold for N consecutive frames.
- **UWB start event sending:** sends a compact 4-character ASCII payload periodically via `AT+TAG_SEND` (every ~300ms when paired).
- **BLE pairing/config:** mobile app reads Tag UWB address and writes Anchor network config, which is stored in NVS.
- **LED feedback:** 8×8 WS2812 animations for standby, running, pairing, OTA.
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
| WS2812 Data | `PIN_WS2812 = 4` |
| OTA Button (active‑low) | `PIN_OTA_BTN = 3` |
| I2C SDA | `I2C_SDA = 1` |
| I2C SCL | `I2C_SCL = 2` |
| UWB RX (ESP32 RX) | `UWB_RX = 44` |
| UWB TX (ESP32 TX) | `UWB_TX = 43` |
| UWB Baud | `115200` |

> If you’re using a different ESP32‑S3 board variant, confirm these pins match your board’s pin mapping.

---

## Communication architecture

- **BLE:** pairing + configuration only  
  - Tag advertises via BLE (name `Tag-<MAC>`).
  - App reads Tag’s UWB address from `BLE_UWB_INFO_UUID`.
  - App writes Anchor network config JSON to `BLE_NETWORK_CFG_UUID`.
- **UWB:** all timing-relevant data is sent over UWB (this sketch currently sends only the start-age field).
- **OTA:** Wi‑Fi is used only during OTA mode.

---

## Pairing flow (what the code does)

1. Tag starts BLE advertising on boot (`startBLE()`).
2. App discovers Tag and reads `BLE_UWB_INFO_UUID`, which contains JSON like:
   ```json
   {"uwb_address":"TAGxxxxxx","device_type":"tag"}
   ```
3. App writes network config JSON to `BLE_NETWORK_CFG_UUID`:
   ```json
   {"network_id":"REYAX123","anchor_address":"ANCH0001"}
   ```
4. Tag stores config in NVS keys:
   - `uwb_network`
   - `anchor_addr`
   - `paired` (bool)
5. Tag calls `configureUWB()` and flashes green pixel to confirm pairing.

### Unpairing

Write `{"unpair":true}` to the control characteristic (`BLE_CONTROL_UUID`) to clear NVS pairing keys and mark `paired=false`.

---

## OTA usage

### Enter OTA on boot
Hold the OTA button **≥ 5 seconds during boot** to enter OTA mode.

### Enter OTA while running
Hold the button **≥ 5 seconds** during normal operation to start Wi‑Fi + OTA.

OTA uses:
- Hostname: `sprint-tag`
- Password: `U`
- Wi‑Fi creds are expected in `secrets.h`:
  - `WIFI_SSID`
  - `WIFI_PASS`

> In OTA mode the sketch stops BLE advertising and runs `ArduinoOTA.handle()` in the loop while showing a purple pulse animation.

---

## How start detection works (TOF)

The loop reads TOF distance (`tof_cm`) when new data is ready. The algorithm:

- Establishes `baseline_cm` once from the first valid TOF reading.
- Computes `drop_cm = baseline_cm - cur_cm` (clamped).
- A start event triggers when:
  - `cur_cm >= MIN_ABS_CM` and `drop_cm >= MIN_DROP_CM`
  - for `BELOW_CONSEC_REQUIRED` consecutive frames
  - while `startArmed == true`
- After triggering:
  - `startArmed` becomes false until the runner clears.
  - A hold window `TRIGGER_HOLD_MS` prevents immediate re-arming.
  - Re-arming requires `ABOVE_CONSEC_REQUIRED` consecutive “clear” frames.

Key constants (from the sketch):
- `MIN_DROP_CM = 10`
- `BASELINE_MAX_CM = 183`
- `BELOW_CONSEC_REQUIRED = 2`
- `ABOVE_CONSEC_REQUIRED = 2`
- `TRIGGER_HOLD_MS = 500`

---

## UWB payload details (as implemented)

`pollUWB()` sends a packet every ~300ms when `isPaired == true`.

### Payload
A **4-character ASCII field** representing start age:

- `"0000"` .. `"9999"`: age in milliseconds since start triggered (clamped to 9.999s)
- `"-001"`: sentinel meaning “no start event pending”

### AT command format
```text
AT+TAG_SEND=4,<ageStr>
```

Example:
```text
AT+TAG_SEND=4,0042
AT+TAG_SEND=4,-001
```

> The sketch currently reads and prints incoming UWB lines but does **not** parse them into `uwb_distance_cm` yet.

---

## LED states

| PowerState | Meaning | Animation |
|---|---|---|
| `AWAKE_STANDBY` | Ready / armed | rotating blue row |
| `AWAKE_RUNNING` | Start recently triggered | green waves |
| `PAIRING_MODE` | Pairing active | purple breathing |
| `OTA_MODE` | OTA in progress | purple pulse |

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

## Current limitations / known gaps (based on the sketch)

- **`uwb_distance_cm` is never updated**: UWB receive lines are not parsed yet.
- **“Sleep” on short button press is not implemented**: the code prints a message but does not enter deep sleep/light sleep.

---

## Configuration notes

### DEBUG_FIXED_UWB
At the top of the file:
```cpp
static const bool DEBUG_FIXED_UWB = true;
```

- `true`: skips BLE/NVS pairing; uses hard-coded debug addresses/network.
- `false`: derives Tag UWB address from MAC and loads pairing from NVS.

---

## File map (key functions)

- **LED animations:** `ledsStandby()`, `ledsGreenWaves()`, `ledsPairingMode()`, `ledsOTAPulse()`
- **BLE:** `startBLE()`, `updateBLEStatus()`, callbacks `SvrCB`, `NetworkCfgCB`, `CtrlCB`
- **UWB:** `sendAT()`, `uwbSync()`, `configureUWB()`, `pollUWB()`
- **OTA:** `startWiFiAndOTA()`
- **Main control:** `setup()`, `loop()`

---

## License

Add your preferred license here.
