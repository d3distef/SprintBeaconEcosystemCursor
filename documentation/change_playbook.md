# Change Playbook (Cross-Layer)

**Last verified:** 2026-01-11

Use this template when asking the agent for changes:

**Change request:** <one sentence>

**Origin:** Tag / Anchor / Android

**Transport path:** Tag→Anchor (UWB) and/or Anchor→App (BLE)

**Where shown:** Main screen / History / Settings

**Acceptance criteria:**
- [ ] Protocol updated (`documentation/protocol.yaml`)
- [ ] Tag updated (`firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino` - if origin is Tag)
- [ ] Anchor updated (`firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino` - if origin is Tag or shown on app)
- [ ] Android updated (`mobile app/MVPBLE-main/` - parser + UI)
  > **Note:** Mobile app internal structure was not fully audited; verify file locations match actual codebase.
- [ ] Backward compatible
- [ ] Manual test steps provided

## Recommendation
For new app-visible fields, prefer extending STATUS JSON so old apps can ignore unknown keys and new apps can show them.
