# Sprint Beacon Architecture

**Last verified:** 2026-01-11 (against firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino and firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino)

## Components
- **Tag** (athlete): ESP32-S3-Zero. Sends UWB telemetry to Anchor. BLE used for pairing/config.
- **Anchor** (finish gate): ESP32-S3. Receives Tag UWB telemetry, runs timing logic, exposes status over BLE.
- **Android App**: Kotlin/Jetpack Compose. BLE central. Displays live timing, saves history. Auto-reconnects on disconnect.

## Data paths

### 1) UWB (Tag → Anchor)
- Tag periodically transmits a small ASCII payload (4 bytes: start age field only).
- Anchor parses the payload, updates internal state (start age, distance, etc.).
- Battery monitoring removed in v0.2.

### 2) BLE (Anchor → Android)
Anchor provides a BLE service + characteristics:
- STATUS JSON (READ/NOTIFY): primary extensible channel for new fields.
- CONTROL JSON (WRITE): commands like arm/disarm.
- RANGE (uint16 cm, READ/NOTIFY): current ToF range.
- SPRINT (uint32 ms, READ/NOTIFY): sprint time.

UUIDs and formats live in `documentation/protocol.yaml`.

## Power States

### Anchor Power States
- **AWAKE_STANDBY**: Idle, ready for arm command or Tag start
- **AWAKE_RUNNING**: Sprint in progress
- **OTA_MODE**: Firmware update in progress (WiFi + OTA handler active)

### Tag Power States
- **AWAKE_STANDBY**: Ready for sprint, blue rotating row animation
- **AWAKE_RUNNING**: Start triggered, green waves animation
- **PAIRING_MODE**: BLE pairing active, purple breathing
- **OTA_MODE**: Firmware update in progress, purple pulse

### Anchor Phase Machine
- **STANDBY**: Idle, waiting for arm command or Tag start
- **ARMED**: App requested run (AUTO mode), random delay underway
- **COUNTDOWN**: (uses same target as ARMED in current implementation)
- **RUNNING**: Sprint in progress (waiting for finish)
- **FINISHED**: Sprint completed (show result briefly, then return to standby)

### Start Modes
- **AUTO_START**: Start time is moment random delay ends on Anchor (reaction time testing)
- **TAG_START**: Start time is received from Tag over UWB (full sprint timing)

## Android Auto-Reconnect
- App automatically resumes scanning when BLE connection drops
- Reconnects to last known device without user intervention
- Shows "Reconnecting..." indicator instead of error dialogs
- Maximum 10 reconnect attempts with 2-second delays

## Naming
- "Tag" == athlete/tracker beacon.
- "Anchor" == finish beacon / timing gate.

## Where to make changes
- **New telemetry from Tag**: update UWB packet spec + Tag TX + Anchor RX.
- **New UI field**: prefer adding to STATUS JSON, then update Android parsing + UI.
