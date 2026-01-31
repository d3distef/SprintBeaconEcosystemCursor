# Wearable Tag Integration Notes

## What Was Created

1. **WearableTagUWB.ino** - Complete firmware for the wearable device
   - Follows existing Tag/Anchor patterns
   - Reuses common modules (UwbReyax, OtaSupport, SBLog, Diag)
   - Integrates cleanly with existing system

2. **README.md** - Setup and configuration instructions

## Integration Points

### UWB Communication

The wearable uses the **same UWB command protocol** as the existing Tag:
- Receives: `ARM_COUNTDOWN`, `GO`, `RESET` (same as Tag)
- Sends: Split packets, user identity, arm requests (new formats)

### Anchor Compatibility

**Current Anchor firmware will work** with the wearable:
- Anchor already sends `ARM_COUNTDOWN`, `GO`, `RESET` to all tags
- Anchor already receives Tag packets via `+ANCHOR_RCV=...`
- Wearable packets will be received but not parsed (graceful degradation)

### Optional Anchor Enhancements (Future)

To fully utilize wearable features, Anchor could be enhanced to:

1. **Parse split packets** (`"S####A##"` format):
   ```cpp
   // In handleAnchorRcv() or similar:
   if (parsed.payload.startsWith("S") && parsed.payload.length() >= 8) {
     uint32_t splitAge = parsed.payload.substring(1, 5).toInt();
     uint8_t accelQuantized = parsed.payload.substring(6, 8).toInt();
     // Store split data for this tag
   }
   ```

2. **Parse user identity** (`"U##"` format):
   ```cpp
   if (parsed.payload.startsWith("U") && parsed.payload.length() >= 3) {
     uint8_t userId = parsed.payload.substring(1, 3).toInt();
     tags[tagIdx].userId = userId;  // Add userId field to TagInfo struct
   }
   ```

3. **Include user ID in BLE status JSON**:
   ```json
   {
     "phase": 3,
     "sprint_ms": 1234,
     "user_id": 5,
     "user_name": "Runner 5"
   }
   ```

**These are additive changes** - existing Tag/Anchor flow remains unchanged.

## System Behavior

### With Wearable Present

1. **Arming**: 
   - App arms via Anchor (existing flow)
   - OR wearable can request arm via touchscreen
   - Anchor broadcasts `ARM_COUNTDOWN` to all devices (Tag + Wearable)

2. **During Run**:
   - Tag sends start event (existing)
   - Wearable sends high-frequency splits (new)
   - Anchor receives both, processes as available

3. **Finish**:
   - Anchor detects finish, sends `RESET` to all devices
   - All devices return to standby

### Without Wearable

- System works exactly as before
- No changes to existing Tag/Anchor behavior
- Wearable is truly optional

## Testing Recommendations

1. **Basic connectivity**: Verify wearable receives UWB commands from Anchor
2. **Split transmission**: Monitor UWB traffic during run
3. **Touchscreen**: Test user selection and arming
4. **IMU**: Verify acceleration data collection
5. **Display**: Check all UI screens render correctly

## Known Limitations

1. **TFT_eSPI configuration**: User must configure library for ST7789V2
2. **IMU library**: QMI8658 driver is simplified - may need refinement
3. **Touch library**: CST816T driver is basic - may need calibration
4. **Anchor parsing**: Split/user data not yet parsed by Anchor (graceful degradation)

## Future Enhancements

- NVS pairing (currently uses DEBUG_FIXED_UWB)
- Split data storage/playback
- Personal best tracking
- More sophisticated IMU processing
- Gesture recognition on touchscreen
