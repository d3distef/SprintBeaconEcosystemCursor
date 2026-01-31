# Refactor: Duplicate Analysis

**Date:** 2026-01-11

## UWB Domain Duplicates

### Identical Functions
- `sendAT()` - Nearly identical (Anchor has extra debug output)
- `uwbSync()` - Identical

### Similar Functions (should be combined)
- `configureUWB()` (Tag) vs `initUWB()` (Anchor) - Same pattern, different mode (0 vs 1)
- `pollUWB()` - Tag sends data, Anchor receives; but line reading is duplicated

### Anchor-Only (but belongs in UwbReyax)
- `parseAnchorRcv()` - Must keep idx+12 offset

### Line Reading
- Both have `while(UWB.available())` line accumulation - should be shared

## LED Domain Duplicates

### Identical Functions
- `XY()`, `XYc()` - Identical
- `showStatusPixel()` - Identical
- `ledsStandby()` - Identical
- `ledsGreenWaves()` - Identical
- `ledsOTAPulse()` - Identical
- `ledsChargingRings()` - Identical
- `ledsFullyCharged()` - Identical

### Role-Specific (keep but in common module)
- `ledsFire()` - Anchor only
- `ledsRainbow()` - Anchor only
- `ledsPairingMode()` - Tag only

## OTA Domain Duplicates

### Similar Functions (should be combined)
- `startWiFiForOTA()` (Anchor) vs `startWiFiAndOTA()` (Tag)
  - Anchor: STA+AP fallback, no BLE stop
  - Tag: STA only, stops BLE
- `startWebDebug()` - Similar but different AP names/hostnames

## BLE Domain Duplicates

### Similar Patterns
- `SvrCB` class - Similar but different debug macros
- `startBLE()` - Different characteristics but similar boilerplate
- Characteristic creation - Similar patterns

### Tag-Only
- `NetworkCfgCB` - Tag pairing callback
- `CtrlCB` - Different logic (pairing vs arm/mode)

## TOF Domain

### Different Purposes
- Tag: Start detection (drop detection)
- Anchor: Finish detection (drop detection)
- Similar algorithms but different state machines
- **Decision:** Keep in sketches (not enough duplication to extract)
