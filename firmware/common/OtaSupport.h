#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>

// ================================================================================
// OTA Support - Common WiFi + ArduinoOTA Setup
// ================================================================================
// This module owns ALL WiFi + ArduinoOTA setup + handlers
// Role-specific policy is passed in via config/params/callbacks

// OTA configuration structure
struct OtaConfig {
  const char* hostname;           // OTA hostname (e.g., "Anchor_Beacon" or "sprint-tag")
  const char* password;           // OTA password (e.g., "U")
  const char* wifiSsid;           // WiFi SSID from secrets.h
  const char* wifiPass;           // WiFi password from secrets.h
  
  // WiFi connection policy
  bool enableApFallback;          // If true, create AP if STA fails (Anchor behavior)
  const char* apSsidPrefix;        // AP SSID prefix (e.g., "AnchorBeacon-" or "sprint-tag-debug-")
  const char* apPassword;          // AP password (nullptr for open)
  
  // Callbacks (optional, can be nullptr)
  void (*onStart)();               // Called when OTA starts
  void (*onEnd)();                 // Called when OTA ends
  void (*onProgress)(unsigned int progress, unsigned int total);  // Progress callback
  void (*onError)(ota_error_t error);  // Error callback
  
  // Optional: stop BLE when OTA begins (Tag behavior)
  void (*stopBleCallback)();      // Callback to stop BLE (can be nullptr)
};

// Start WiFi and OTA with configuration
// Returns: true on success, false on failure
// Note: This function handles STA connection, AP fallback (if enabled), and ArduinoOTA setup
bool otaStart(const OtaConfig& config);

// Handle OTA updates (call this in loop() during OTA mode)
void otaHandle();

// Check if OTA is active
bool otaIsActive();
