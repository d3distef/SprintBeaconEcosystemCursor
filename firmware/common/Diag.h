#pragma once

#include <Arduino.h>
#include <stdarg.h>

// ================================================================================
// Unified Diagnostic/Logging Facade
// ================================================================================
// Provides consistent DIAGD/DIAGI/DIAGW/DIAGE macros that route to:
// - Serial (DEBUG_MODE=1)
// - SBLog (DEBUG_MODE=2)
// - No-op (DEBUG_MODE=0)
//
// Supports DIAG_VISUAL_ONLY mode (Tag only) where all logging is disabled.

// Forward declaration - SBLog functions available when DEBUG_MODE==2
#if (DEBUG_MODE == 2)
  #include "SBLog.h"
#endif

// ================================================================================
// Macro Definitions
// ================================================================================

#if DIAG_VISUAL_ONLY
  // Visual-only mode: all logging disabled
  #define DIAGD(tag, fmt, ...) do{}while(0)
  #define DIAGI(tag, fmt, ...) do{}while(0)
  #define DIAGW(tag, fmt, ...) do{}while(0)
  #define DIAGE(tag, fmt, ...) do{}while(0)

#elif (DEBUG_MODE == 0)
  // No debug output
  #define DIAGD(tag, fmt, ...) do{}while(0)
  #define DIAGI(tag, fmt, ...) do{}while(0)
  #define DIAGW(tag, fmt, ...) do{}while(0)
  #define DIAGE(tag, fmt, ...) do{}while(0)

#elif (DEBUG_MODE == 1)
  // Serial-only mode
  #define DIAGD(tag, fmt, ...) Serial.printf("[%s] " fmt "\n", tag, ##__VA_ARGS__)
  #define DIAGI(tag, fmt, ...) Serial.printf("[%s] " fmt "\n", tag, ##__VA_ARGS__)
  #define DIAGW(tag, fmt, ...) Serial.printf("[%s] WARN: " fmt "\n", tag, ##__VA_ARGS__)
  #define DIAGE(tag, fmt, ...) Serial.printf("[%s] ERROR: " fmt "\n", tag, ##__VA_ARGS__)

#elif (DEBUG_MODE == 2)
  // Web-only mode (SBLog)
  #define DIAGD(tag, fmt, ...) SB_LOGD(tag, fmt, ##__VA_ARGS__)
  #define DIAGI(tag, fmt, ...) SB_LOGI(tag, fmt, ##__VA_ARGS__)
  #define DIAGW(tag, fmt, ...) SB_LOGW(tag, fmt, ##__VA_ARGS__)
  #define DIAGE(tag, fmt, ...) SB_LOGE(tag, fmt, ##__VA_ARGS__)

#else
  // Fallback: no-op
  #define DIAGD(tag, fmt, ...) do{}while(0)
  #define DIAGI(tag, fmt, ...) do{}while(0)
  #define DIAGW(tag, fmt, ...) do{}while(0)
  #define DIAGE(tag, fmt, ...) do{}while(0)
#endif
