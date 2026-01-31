# AI Checklist (must follow)

**Last verified:** 2026-01-11

When implementing a feature that affects the phone UI:

1) Update `documentation/protocol.yaml` (source of truth)
2) Firmware — Tag (`firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`):
   - add/measure field
   - update UWB TX format (in `pollUWB()` function)
3) Firmware — Anchor (`firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino`):
   - update UWB RX parsing (in `parseAnchorRcv()` function)
   - update internal state (TagInfo struct or global variables)
   - expose field to app (prefer STATUS JSON unless binary is required - update BLE status update in `loop()`)
4) Android (`mobile app/MVPBLE-main/`):
   - update BLE parser / data model
   - update UI rendering
   - update persistence (History) if needed
   > **Note:** Mobile app internal structure was not fully audited; verify file locations match actual codebase.
5) Backward compatibility:
   - old app with new firmware should not crash
   - old firmware with new app should show placeholders
6) Test plan:
   - Serial/web logs confirm UWB payload (Tag)
   - Anchor logs confirm parse
   - Android shows value live
