# Missing Code to Add Manually

## 1. Tag Sketch: `handleUwbCommand()` Function

**Location:** `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`  
**Insert after:** Line 629 (after `pollUWB()` function ends)  
**Before:** `// ================================================================================` section for OTA FUNCTIONS

```cpp
// ================================================================================
// UWB Command Handling (Anchor → Tag)
// ================================================================================

static void handleUwbCommand(UwbCommand cmd, uint32_t param, uint32_t now) {
  switch (cmd) {
    case UwbCommand::ARM_COUNTDOWN:
      if (runState == RunState::DISARMED || runState == RunState::WAIT_RESET) {
        runState = RunState::ARMED_COUNTDOWN;
        countdownEndMs = now + param;
        DBG("[UWB] ARM_COUNTDOWN: %lu ms\n", (unsigned long)param);
      }
      break;
      
    case UwbCommand::GO:
      if (runState == RunState::ARMED_COUNTDOWN) {
        runState = RunState::ARMED_RUNNING;
        DBG("[UWB] GO command received\n");
      }
      break;
      
    case UwbCommand::RESET:
      runState = RunState::DISARMED;
      countdownEndMs = 0;
      // Return to standby animation if not in pairing/OTA
      if (powerState == PowerState::AWAKE_STANDBY || powerState == PowerState::AWAKE_RUNNING) {
        powerState = PowerState::AWAKE_STANDBY;
      }
      DBG("[UWB] RESET command received\n");
      break;
      
    default:
      break;
  }
}
```

## 2. Tag Sketch: Update Crossing Event Guard

**Location:** `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`  
**Line:** ~1070  
**Replace:** The entire `if (startTriggered && !prevStartTriggered)` block

**Current code:**
```cpp
  // Handle start edge (trigger only on rising edge: false -> true)
  if (startTriggered && !prevStartTriggered) {
    tStartTriggeredTime = now;
    startTimestamp = now;  // Will be sent via UWB in next poll

    DBG("\n========================================\n");
    DBG("[START] Runner crossed start line!\n");
    DBG("[START] TOF: %ld cm | UWB dist: %ld cm\n",
        (long)tof_cm, (long)uwb_distance_cm);
    DBG("[START] Timestamp: %lu ms\n", (unsigned long)startTimestamp);
    DBG("========================================\n\n");
  }
```

**Replace with:**
```cpp
  // Handle start edge (trigger only on rising edge: false -> true)
  // Only valid during ARMED_RUNNING state (synchronized with Anchor)
  if (startTriggered && !prevStartTriggered) {
    if (runState == RunState::ARMED_RUNNING) {
      tStartTriggeredTime = now;
      startTimestamp = now;  // Will be sent via UWB in next poll

      DBG("\n========================================\n");
      DBG("[START] Runner crossed start line!\n");
      DBG("[START] TOF: %ld cm | UWB dist: %ld cm\n",
          (long)tof_cm, (long)uwb_distance_cm);
      DBG("[START] Timestamp: %lu ms\n", (unsigned long)startTimestamp);
      DBG("========================================\n\n");
    } else {
      // Ignore crossing events when not in ARMED_RUNNING state
      DBG("[START] Ignored crossing (not in ARMED_RUNNING state)\n");
    }
  }
```

## Summary

After adding these two pieces:
1. ✅ Tag will receive and handle UWB commands from Anchor
2. ✅ Tag will only process crossing events during ARMED_RUNNING
3. ✅ All other functionality is already implemented

The implementation is complete once these two code blocks are added.
