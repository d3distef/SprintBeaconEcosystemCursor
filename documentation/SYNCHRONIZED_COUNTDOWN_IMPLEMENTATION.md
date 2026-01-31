# Synchronized Countdown Implementation Checklist

**Date:** 2026-01-11  
**Status:** Implementation in progress

## Requirement Analysis

### A) Arm/Disarm from Mobile App → Anchor via BLE
- ✅ **EXISTS**: Anchor handles `{"arm":1}` in `CtrlCB::handleWrite()` (line 338-358)
- ✅ **EXISTS**: Sets `armRequested=true` flag
- ✅ **EXISTS**: Random countdown 2000-5000ms in `armWithRandomCountdown()` (line 664-673)
- **CHANGE**: None needed

### B) Coordinated Countdown Phase
- ✅ **EXISTS**: Anchor shows FIRE animation during ARMED/COUNTDOWN (line 950, 962)
- ❌ **MISSING**: Anchor doesn't send UWB commands to Tags
- ❌ **MISSING**: Tag doesn't receive/parse UWB commands
- ❌ **MISSING**: Tag doesn't have countdown state
- ❌ **MISSING**: Tag doesn't show FIRE during countdown
- **CHANGE**: Add UWB command protocol, Tag state machine, command parsing

### C) GO Phase
- ✅ **EXISTS**: Anchor records `runStartMs = now` when countdown ends (line 966)
- ✅ **EXISTS**: Anchor switches to GREEN animation in RUNNING (line 989)
- ❌ **MISSING**: Anchor doesn't send GO command to Tags
- ❌ **MISSING**: Tag doesn't receive GO command
- ❌ **MISSING**: Tag doesn't switch to GREEN on GO
- **CHANGE**: Add GO command sending/parsing

### D) Sprint Phase + Animation Locking
- ✅ **EXISTS**: Anchor shows GREEN in RUNNING (line 989)
- ❌ **MISSING**: Tag doesn't lock animations during armed/running
- ❌ **MISSING**: Tag can still change animations based on TOF (should be locked)
- **CHANGE**: Add state-based animation locking on Tag

### E) Tag Crossing Event
- ✅ **EXISTS**: Tag stores local time when sensing runner pass (line 1039)
- ✅ **EXISTS**: Tag computes offset = (sendTimeLocal - senseTimeLocal) (implicit in current code)
- ✅ **EXISTS**: Anchor reconstructs crossing time (line 491: `tagStartReceivedMs = nowMs - (uint32_t)startAge`)
- ❌ **MISSING**: Only valid during ARMED/RUNNING state (currently always valid)
- **CHANGE**: Add state guard for crossing events

### F) Finish Phase + Reset
- ✅ **EXISTS**: Anchor detects finish via TOF (line 1005-1032)
- ✅ **EXISTS**: Anchor shows rainbow celebration (line 1050)
- ✅ **EXISTS**: Anchor records `sprintMs = now - runStartMs` (line 1007)
- ❌ **MISSING**: Anchor doesn't send RESET command after celebration
- ❌ **MISSING**: Tag doesn't receive RESET command
- ❌ **MISSING**: Tag doesn't return to standby on RESET
- **CHANGE**: Add RESET command sending/parsing

### G) Results
- ✅ **EXISTS**: Anchor has `runStartMs` (GO instant) (line 966)
- ✅ **EXISTS**: Anchor has `sprintMs` (finish time) (line 1007)
- ❌ **MISSING**: Tag split times (crossing events) not tracked
- **CHANGE**: Add split time tracking on Tag (optional enhancement)

## UWB Command Protocol

**Format (compact, REQUIRED)**: payload **must be ≤ 5 ASCII chars** (RYUW122 limitation observed in practice).
- `C####` - Enter/refresh countdown, where #### is **ms remaining** (0000–9999). Example: `C4240`
- `GO` - Transition to GO/RUNNING
- `RST` - Return to standby

**Legacy (deprecated, still accepted by Tag parser for compatibility)**:
- `ARM:COUNT:<ms>`
- `ARM:GO`
- `ARM:RESET`

**Implementation**:
- Anchor sends via `AT+ANCHOR_SEND=<tagAddr>,<len>,<payload>`
- Tag parses from `+TAG_RCV=` lines
- Commands are 4-12 ASCII characters (fits in existing payload structure)

## State Machine Changes

### Anchor (minimal changes)
- ✅ Phase enum already exists (STANDBY, ARMED, COUNTDOWN, RUNNING, FINISHED)
- **ADD**: Send UWB commands at phase transitions

### Tag (new state machine)
- **ADD**: RunState enum (DISARMED, ARMED_COUNTDOWN, ARMED_RUNNING, WAIT_RESET)
- **ADD**: State transitions based on UWB commands
- **MODIFY**: Animation selection based on RunState (not just PowerState)
