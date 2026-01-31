#include "OtaSupport.h"
#include <ESPmDNS.h>

static bool g_otaActive = false;

bool otaStart(const OtaConfig& config) {
  // Stop BLE if callback provided (Tag behavior)
  if (config.stopBleCallback) {
    config.stopBleCallback();
  }
  
  // Configure WiFi
  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setSleep(false);
  WiFi.begin(config.wifiSsid, config.wifiPass);
  
  // Wait for STA connection
  uint32_t t0 = millis();
  uint32_t timeoutMs = config.enableApFallback ? 12000 : 8000;
  
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) {
    delay(100);
  }
  
  // AP fallback (Anchor behavior)
  if (WiFi.status() != WL_CONNECTED && config.enableApFallback) {
    // Generate unique AP SSID from MAC
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char apSsid[40];
    
    if (config.apSsidPrefix) {
      snprintf(apSsid, sizeof(apSsid), "%s%02X%02X%02X", 
               config.apSsidPrefix, mac[3], mac[4], mac[5]);
    } else {
      snprintf(apSsid, sizeof(apSsid), "Beacon-%02X%02X%02X", mac[3], mac[4], mac[5]);
    }
    
    WiFi.mode(WIFI_AP);
    if (config.apPassword && strlen(config.apPassword) >= 8) {
      WiFi.softAP(apSsid, config.apPassword);
    } else {
      WiFi.softAP(apSsid);
    }
  }
  
  // Setup ArduinoOTA
  ArduinoOTA.setHostname(config.hostname);
  ArduinoOTA.setPassword(config.password);
  
  // Register callbacks
  if (config.onStart) {
    ArduinoOTA.onStart(config.onStart);
  }
  
  if (config.onEnd) {
    ArduinoOTA.onEnd(config.onEnd);
  }
  
  if (config.onProgress) {
    ArduinoOTA.onProgress(config.onProgress);
  }
  
  if (config.onError) {
    ArduinoOTA.onError(config.onError);
  }
  
  ArduinoOTA.begin();
  g_otaActive = true;
  
  return true;
}

void otaHandle() {
  if (g_otaActive) {
    ArduinoOTA.handle();
  }
}

bool otaIsActive() {
  return g_otaActive;
}
