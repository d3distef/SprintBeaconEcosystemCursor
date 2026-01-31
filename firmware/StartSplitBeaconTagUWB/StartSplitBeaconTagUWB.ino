/*
  ================================================================================
  Sprint Timer - TAG BEACON (Start Gate)
  ESP32-S3 Zero/Mini - Firmware v2.0
  ================================================================================
  
  PURPOSE:
  This device acts as a START GATE for sprint timing. When a runner crosses
  the start line (detected by TOF sensor), it triggers the start of the sprint
  and sends the start signal to the paired Anchor beacon via UWB.
  
  COMMUNICATION ARCHITECTURE:
  - BLE: Used ONLY for pairing and configuration (shares UWB network info)
  - UWB: ALL timing data and communication with Anchor
  - NO ESP-NOW (removed completely)
  
  FEATURES:
  - BLE pairing with Anchor to exchange UWB network configuration
  - TOF sensor for optical start detection (no beam-break required)
  - UWB-only communication with Anchor for all timing data
  - LED animations for visual feedback
  - OTA firmware updates
  
  HARDWARE:
  - ESP32-S3 Zero/Mini
  - VL53L1X TOF sensor (I2C) for start line detection
  - REYAX UWB module (UART) for distance measurement and communication
  - WS2812 8x8 LED matrix for status display
  - Momentary button for wake/sleep/OTA
  
  PAIRING PROCESS:
  1. User opens mobile app and connects to Anchor via BLE
  2. User taps "Add Tag" in app
  3. App scans for nearby Tags advertising via BLE
  4. User selects Tag from list
  5. App reads Tag's UWB address from BLE characteristic
  6. App writes Anchor's UWB network ID to Tag via BLE
  7. Tag configures UWB module with Anchor's network
  8. Tag saves config to NVS (non-volatile storage)
  9. Tag confirms pairing (green flash)
  10. All subsequent communication happens via UWB (BLE can be disabled)
  
  POWER STATES:
  - AWAKE_STANDBY: Ready for sprint, blue rotating row animation
  - AWAKE_RUNNING: Start triggered, green waves animation
  - PAIRING_MODE: BLE pairing active, purple breathing
  - OTA_MODE: Firmware update in progress, purple pulse
  
  ================================================================================
*/

// =================== Configuration Switches ===================
// These are compile-time switches that change behavior without editing code elsewhere.
#define DIAG_VISUAL_ONLY 0  // 1 = LED-only error reporting (no Serial needed)
#define DEBUG_MODE 2        // 1 = enable extra debug Serial output

// ESP-IDF low-level headers (used for deeper ESP32 control if needed)
#include "driver/gpio.h"
#include "driver/rtc_io.h"

// =================== Library Includes ===================
// Each include is a feature area used by this firmware.
#include <WiFi.h>               // For OTA only (also used to read MAC address)
#include <ArduinoOTA.h>         // Over-the-air firmware updates
#include <FastLED.h>            // LED control (8x8 WS2812 matrix)
#include <Preferences.h>        // Non-volatile storage (NVS) to remember pairing info
#include <NimBLEDevice.h>       // Bluetooth Low Energy (pairing only)
#include <Wire.h>               // I2C communication (TOF sensor)
#include <SparkFun_VL53L1X.h>   // TOF sensor library (VL53L1X)
#include "../common/secrets.h"  // WiFi credentials for OTA
#include <stdarg.h>

// Common modules
#include "../common/UwbReyax.h"
#include "../common/UwbReyax.cpp"
#include "../common/LedMatrix8x8.h"
#include "../common/LedMatrix8x8.cpp"
#include "../common/OtaSupport.h"
#include "../common/OtaSupport.cpp"
#include "../common/BleUtils.h"
#include "../common/BleUtils.cpp"
#include "../common/Diag.h"

// Web debug logger (only compiled when DEBUG_MODE == 2)
#if (DEBUG_MODE == 2) && !DIAG_VISUAL_ONLY
  #include <ESPmDNS.h>
  #include <WebServer.h>
  #include <WebSocketsServer.h>  // Required by SBLog
  #include "../common/SBLog.h"
  #include "../common/SBLogPage.h"
  #include "../common/SBLog.cpp"
  static WebServer dbgServer(80);
  static bool g_webDbgStarted = false;
#endif



// =================== Debug / Fixed UWB Mode ===================
// If true, pairing is skipped and hard-coded UWB settings are used.
// If false, UWB settings come from NVS (after BLE pairing).
static const bool DEBUG_FIXED_UWB = true;  // <-- flip to false to use BLE pairing

// When DEBUG_FIXED_UWB == true, these are used instead of NVS/BLE pairing
static const char DEBUG_UWB_NETWORK[] = "REYAX123";     // must match Anchor
static const char DEBUG_TAG_ADDRESS[] = "TAG00001";     // Tag's UWB address
static const char DEBUG_ANCHOR_ADDRESS[] = "ANCH0001";  // Anchor's UWB address

// =================== Hardware Pin Definitions ===================

// LED Matrix (WS2812 8x8 grid)
static const uint8_t PIN_WS2812 = 4;
static const int NUM_LEDS = 64;

// User Input
// NOTE: This firmware *detects* short vs long press in loop,
// but the "sleep" behavior is currently only a debug print (no actual sleep call).
static const uint8_t PIN_OTA_BTN = 3;  // Short <5s = (logs "sleep"), Long ≥5s = OTA


// I2C Bus (TOF Sensor)
// These are ESP32-S3 pin numbers used for the I2C data/clock lines.
#define I2C_SDA 1
#define I2C_SCL 2

// UART (UWB Module)
// ESP32-S3 uses hardware serial port 1 with these RX/TX pins.
static const int UWB_RX = 44;
static const int UWB_TX = 43;
static const int UWB_BAUD = 115200;

// =================== LED Matrix Setup ===================
// FastLED uses this array as the "framebuffer" for LEDs.
CRGB leds[NUM_LEDS];



// =================== Power State Management ===================
// High-level device mode. Your loop behavior is mainly controlled by this.
enum class PowerState : uint8_t {
  AWAKE_STANDBY,  // Awake and ready, blue rotating row
  AWAKE_RUNNING,  // Start triggered, green waves
  PAIRING_MODE,   // BLE pairing active, purple breathing
  OTA_MODE        // Firmware update in progress, purple pulse
};

// =================== Run State Management ===================
// Synchronized run state (controlled by Anchor via UWB commands)
enum class RunState : uint8_t {
  DISARMED,        // Idle, waiting for arm command
  ARMED_COUNTDOWN, // Countdown phase (show fire animation)
  ARMED_RUNNING,   // GO phase (show green animation, locked)
  WAIT_RESET       // Waiting for reset command to return to standby
};

// Current state when the device is running
static PowerState powerState = PowerState::AWAKE_STANDBY;
static RunState runState = RunState::DISARMED;  // Synchronized run state
static uint32_t countdownEndMs = 0;  // When countdown ends (for local tracking)

// =================== TOF Sensor Setup ===================
// This object talks to the VL53L1X over I2C.
SFEVL53L1X tof;

// TOF detection thresholds (in CENTIMETERS)
// The TOF continuously reads distance; you compute a baseline and detect a "drop"
// when a runner gets in front of the sensor.
static const uint16_t MIN_ABS_CM = 1;         // Ignore 0/invalid readings
static const uint16_t MIN_DROP_CM = 10;       // How big the distance drop must be to count as a person
static const uint16_t BASELINE_MAX_CM = 183;  // Baseline clamped to 6 feet

// Consecutive frame requirements for debouncing
// You require the "drop" to be seen for N consecutive reads before triggering start,
// and require a stable "no drop" for N reads before re-arming.
static const uint8_t BELOW_CONSEC_REQUIRED = 2;
static const uint8_t ABOVE_CONSEC_REQUIRED = 2;

// Extended trigger hold window for narrow TOF beam
// After detecting a person, you keep a short "hold window" to avoid rapid re-arming
// while the runner is still near the sensor.
static const uint32_t TRIGGER_HOLD_MS = 500;

// TOF detection state variables
static uint16_t baseline_cm = 0;                     // "Normal" distance when no one is present
static uint8_t belowConsec = 0;                      // How many consecutive "drop" readings we’ve seen
static uint8_t aboveConsec = ABOVE_CONSEC_REQUIRED;  // How many consecutive "no drop" readings we’ve seen
static bool startArmed = true;                       // True = ready to detect a start event
static int32_t tof_cm = -1;                          // Latest TOF reading (cm); -1 = unknown/not ready
static uint32_t lastTriggerDetectionMs = 0;          // Last time we saw "runner present"

// =================== Runtime State Variables ===================
// These track the "edge" of the start event and timestamps.
static bool prevStartTriggered = false;   // Helps detect rising edge (false -> true)
static uint32_t tBoot = 0;                // Boot time (ms since power on)
static uint32_t tStartTriggeredTime = 0;  // When we last triggered a start
static int32_t startTimestamp = -1;       // -1 = no start pending; >=0 = timestamp to send over UWB
static bool startCrossingDetected = false;  // True after first crossing detected (prevents multiple crossings)
static bool showingCelebration = false;     // True when showing celebration animation (persists until RESET)

// =================== UWB Configuration ===================
// These are loaded from NVS after pairing or set during pairing.

// Our UWB address (unique per device, derived from MAC)
// This starts as a placeholder and is filled during setup().
char MY_UWB_ADDRESS[16] = "TAG000000";  // Will be set from MAC address

// Anchor's UWB network configuration (received during pairing)
char ANCHOR_UWB_NETWORK[16] = "";  // e.g., "REYAX123"
char ANCHOR_UWB_ADDRESS[16] = "";  // e.g., "ANCH0001"
bool isPaired = false;             // True if we have valid network config

// UWB distance tracking
// NOTE: In the code shown, this variable is never updated because responses are not parsed yet.
static int32_t uwb_distance_cm = -1;  // Current distance to Anchor in cm

// =================== BLE Configuration ===================
// BLE is used ONLY for pairing and configuration (not for timing).

// BLE Service and Characteristic UUIDs
#define BLE_SERVICE_UUID "b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0a1"
#define BLE_STATUS_UUID "b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0b2"       // READ|NOTIFY
#define BLE_UWB_INFO_UUID "b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0c6"     // READ (our UWB addr)
#define BLE_NETWORK_CFG_UUID "b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0c7"  // WRITE (Anchor config)
#define BLE_CONTROL_UUID "b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0c5"      // WRITE (commands)

// BLE objects
// These are the core NimBLE pointers you use for server/advertising/characteristics.
static NimBLEServer* bleServer = nullptr;
static NimBLEService* bleService = nullptr;
static NimBLECharacteristic* chStatus = nullptr;
static NimBLECharacteristic* chUwbInfo = nullptr;     // Advertise our UWB address
static NimBLECharacteristic* chNetworkCfg = nullptr;  // Receive Anchor's UWB config
static NimBLECharacteristic* chControl = nullptr;
static NimBLEAdvertising* bleAdv = nullptr;
static volatile bool bleClientConnected = false;  // Updated by BLE callbacks

// =================== Non-Volatile Storage ===================
// Stores pairing info across reboots.
Preferences prefs;

// =================== UWB UART Setup ===================
// UART channel 1 is used to talk to the REYAX UWB module.
HardwareSerial UWB(1);

// Debug macros are now in Diag.h (unified facade)
// Use DIAGD, DIAGI, DIAGW, DIAGE instead of DBG
// For backward compatibility, DBG maps to DIAGI
#define DBG(...) DIAGI("DBG", __VA_ARGS__)


// ================================================================================
// LED ANIMATION FUNCTIONS (using common module)
// ================================================================================
// LED functions are now in LedMatrix8x8 module
// Wrapper functions for backward compatibility with existing code

inline uint16_t XY(uint8_t x, uint8_t y) { return ledXY(x, y); }
inline uint16_t XYc(uint8_t x, uint8_t y) { return ledXYc(x, y); }
void showStatusPixel(const CRGB& color) { ledShowStatusPixel(leds, color); }
void ledsStandby(uint32_t now) { ledStandby(leds, now); }
void ledsGreenWaves(uint32_t now) { ledGreenWaves(leds, now); }
void ledsFire(uint32_t now) { ledFire(leds, now); }
void ledsOTAPulse(uint32_t now) { ledOTAPulse(leds, now); }
void ledsPairingMode(uint32_t now) { ledPairingMode(leds, now); }
void ledsChargingRings(uint32_t now, uint8_t pct) { ledChargingRings(leds, now, pct); }
void ledsFullyCharged(uint32_t now) { ledFullyCharged(leds, now); }
// Note: ledsChargingRingsCoolSplit is Tag-specific and not in common module (kept as-is if needed)

// ================================================================================
// BLE CALLBACKS AND FUNCTIONS
// ================================================================================

/*
  BLE Server Callbacks
  Handles connection and disconnection events
*/
class SvrCB : public NimBLEServerCallbacks {
public:
  void onConnect(NimBLEServer* s) {
    (void)s;
    bleClientConnected = true;
    DBG("[BLE] Client connected\n");
  }

  void onConnect(NimBLEServer* s, ble_gap_conn_desc* /*desc*/) {
    onConnect(s);
  }

  void onDisconnect(NimBLEServer* s) {
    bleClientConnected = false;
    DBG("[BLE] Client disconnected\n");
    if (s) s->startAdvertising();  // Automatically keep advertising after disconnect
  }
};

/*
  Network Configuration Characteristic Callback
  Receives Anchor's UWB network configuration during pairing
  
  Expected format: JSON string
  {
    "network_id": "REYAX123",
    "anchor_address": "ANCH0001"
  }
*/
class NetworkCfgCB : public NimBLECharacteristicCallbacks {
public:
  void onWrite(NimBLECharacteristic* c) {
    handleWrite(c);
  }
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& /*ci*/) {
    handleWrite(c);
  }

private:
  void handleWrite(NimBLECharacteristic* c) {
    if (!c) return;

    std::string v = c->getValue();
    DBG("[BLE] Network config write (%u bytes): %s\n", (unsigned)v.size(), v.c_str());

    // Parse JSON to extract network_id and anchor_address
    // NOTE: This is a minimal "string find" approach, not a full JSON parser.
    // It works if the app always sends the same shape and quoting.

    // Look for "network_id":"..."
    size_t netPos = v.find("\"network_id\"");
    if (netPos != std::string::npos) {
      size_t colonPos = v.find(":", netPos);
      size_t firstQuote = v.find("\"", colonPos);
      size_t secondQuote = v.find("\"", firstQuote + 1);

      if (firstQuote != std::string::npos && secondQuote != std::string::npos) {
        std::string netId = v.substr(firstQuote + 1, secondQuote - firstQuote - 1);
        strncpy(ANCHOR_UWB_NETWORK, netId.c_str(), sizeof(ANCHOR_UWB_NETWORK) - 1);
        ANCHOR_UWB_NETWORK[sizeof(ANCHOR_UWB_NETWORK) - 1] = '\0';
      }
    }

    // Look for "anchor_address":"..."
    size_t addrPos = v.find("\"anchor_address\"");
    if (addrPos != std::string::npos) {
      size_t colonPos = v.find(":", addrPos);
      size_t firstQuote = v.find("\"", colonPos);
      size_t secondQuote = v.find("\"", firstQuote + 1);

      if (firstQuote != std::string::npos && secondQuote != std::string::npos) {
        std::string addr = v.substr(firstQuote + 1, secondQuote - firstQuote - 1);
        strncpy(ANCHOR_UWB_ADDRESS, addr.c_str(), sizeof(ANCHOR_UWB_ADDRESS) - 1);
        ANCHOR_UWB_ADDRESS[sizeof(ANCHOR_UWB_ADDRESS) - 1] = '\0';
      }
    }

    DBG("[BLE] Received network config:\n");
    DBG("      Network ID: %s\n", ANCHOR_UWB_NETWORK);
    DBG("      Anchor Address: %s\n", ANCHOR_UWB_ADDRESS);

    // Save to NVS so pairing survives reboot
    prefs.begin("sprint-tag", false);
    prefs.putString("uwb_network", ANCHOR_UWB_NETWORK);
    prefs.putString("anchor_addr", ANCHOR_UWB_ADDRESS);
    prefs.putBool("paired", true);
    prefs.end();

    isPaired = true;

    // Configure UWB module with new network settings
    configureUWB();

    // Confirm pairing with green flash
    showStatusPixel(CRGB::Green);
    delay(500);

    // Exit pairing mode
    powerState = PowerState::AWAKE_STANDBY;

    // Send confirmation via BLE
    if (chStatus) {
      char js[256];
      snprintf(js, sizeof(js),
               "{\"paired\":true,\"network\":\"%s\",\"anchor\":\"%s\"}",
               ANCHOR_UWB_NETWORK, ANCHOR_UWB_ADDRESS);
      bleSetValueString(chStatus, js);
      bleNotifyIfConnected(chStatus, bleClientConnected);
    }

    DBG("[BLE] Pairing complete!\n");
  }
};

/*
  Control Characteristic Callback
  Handles commands from mobile app
*/
class CtrlCB : public NimBLECharacteristicCallbacks {
public:
  void onWrite(NimBLECharacteristic* c) {
    handleWrite(c);
  }
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& /*ci*/) {
    handleWrite(c);
  }

private:
  void handleWrite(NimBLECharacteristic* c) {
    if (!c) return;

    std::string v = c->getValue();
    DBG("[BLE] Control write: %s\n", v.c_str());

    // Enter pairing mode (app asks us to switch into pairing visuals / behavior)
    if (v.find("\"enter_pairing_mode\":true") != std::string::npos || v.find("\"pairing\":true") != std::string::npos) {
      DBG("[BLE] Entering pairing mode\n");
      powerState = PowerState::PAIRING_MODE;

      if (chStatus) {
        const char* ack = "{\"ack\":\"entering_pairing_mode\"}";
        bleSetValueString(chStatus, ack);
        bleNotifyIfConnected(chStatus, bleClientConnected);
      }
    }
    // Unpair (wipe stored config so we require pairing again)
    else if (v.find("\"unpair\":true") != std::string::npos) {
      DBG("[BLE] Unpairing\n");

      memset(ANCHOR_UWB_NETWORK, 0, sizeof(ANCHOR_UWB_NETWORK));
      memset(ANCHOR_UWB_ADDRESS, 0, sizeof(ANCHOR_UWB_ADDRESS));
      isPaired = false;

      prefs.begin("sprint-tag", false);
      prefs.remove("uwb_network");
      prefs.remove("anchor_addr");
      prefs.putBool("paired", false);
      prefs.end();

      if (chStatus) {
        const char* ack = "{\"ack\":\"unpaired\"}";
        bleSetValueString(chStatus, ack);
        bleNotifyIfConnected(chStatus, bleClientConnected);
      }

      DBG("[BLE] Unpaired\n");
    }
  }
};

/*
  Start BLE server and advertising
  BLE is used ONLY for pairing - advertises our UWB address
*/
static void startBLE() {
  DBG("[BLE] Initializing...\n");

  // Generate unique BLE name from MAC address so multiple tags can be distinguished
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char bleName[20];
  snprintf(bleName, sizeof(bleName), "Tag-%02X%02X%02X", mac[3], mac[4], mac[5]);

  NimBLEDevice::init(bleName);

  bleServer = NimBLEDevice::createServer();
  bleServer->setCallbacks(new SvrCB());

  bleService = bleServer->createService(BLE_SERVICE_UUID);

  // Status characteristic (READ | NOTIFY)
  // Used to send status JSON to the app periodically / on changes.
  chStatus = bleCreateCharacteristic(bleService, BLE_STATUS_UUID,
                                      NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);

  // UWB Info characteristic (READ) - advertises our UWB address
  // App reads this so it knows which UWB address belongs to this Tag.
  chUwbInfo = bleCreateCharacteristic(bleService, BLE_UWB_INFO_UUID,
                                      NIMBLE_PROPERTY::READ);

  // Set our UWB address in this characteristic
  char uwbInfo[64];
  snprintf(uwbInfo, sizeof(uwbInfo),
           "{\"uwb_address\":\"%s\",\"device_type\":\"tag\"}",
           MY_UWB_ADDRESS);
  bleSetValueString(chUwbInfo, uwbInfo);

  // Network Config characteristic (WRITE) - receives Anchor's UWB config
  // App writes JSON containing network_id + anchor_address.
  chNetworkCfg = bleCreateCharacteristic(bleService, BLE_NETWORK_CFG_UUID,
                                         NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  chNetworkCfg->setCallbacks(new NetworkCfgCB());

  // Control characteristic (WRITE) - app sends commands (pairing mode, unpair)
  chControl = bleCreateCharacteristic(bleService, BLE_CONTROL_UUID,
                                       NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  chControl->setCallbacks(new CtrlCB());

  // Set initial status
  char status[128];
  snprintf(status, sizeof(status),
           "{\"paired\":%s,\"uwb_address\":\"%s\"}",
           isPaired ? "true" : "false", MY_UWB_ADDRESS);
  bleSetValueString(chStatus, status);

  bleService->start();

  // Start advertising so the app can discover the Tag
  bleAdv = NimBLEDevice::getAdvertising();
  bleStartAdvertising(bleAdv, BLE_SERVICE_UUID);

  // Add UWB address to manufacturer data for easy scanning
  // This is a quick way for the app to identify Tags without connecting first.
  bleAddManufacturerData(bleAdv, 0xA1, 0x01, (const uint8_t*)MY_UWB_ADDRESS, strlen(MY_UWB_ADDRESS));

  DBG("[BLE] Started advertising as '%s'\n", bleName);
  DBG("[BLE] UWB Address: %s\n", MY_UWB_ADDRESS);
}

/*
  Update BLE status characteristic
  Sends current device status to connected app
*/
static void updateBLEStatus() {
  if (!chStatus || !bleClientConnected) return;

  char js[256];
  snprintf(js, sizeof(js),
           "{\"paired\":%s,\"power_state\":%d,\"start_armed\":%s,\"uwb_address\":\"%s\"}",
           isPaired ? "true" : "false",
           (int)powerState,
           startArmed ? "true" : "false",
           MY_UWB_ADDRESS);

  bleSetValueString(chStatus, js);
  bleNotifyIfConnected(chStatus, bleClientConnected);
}

// ================================================================================
// UWB MODULE FUNCTIONS (using common module)
// ================================================================================
// UWB functions are now in UwbReyax module

// UWB line reader instance
static UwbLineReader uwbLineReader(UWB, 256);

/*
  Configure UWB module with current network settings
  Called after pairing or on boot if already paired
*/
static void configureUWB() {
  DBG("[UWB] Configuring module...\n");
  DBG("      Mode: TAG\n");
  DBG("      Network: %s\n", ANCHOR_UWB_NETWORK);
  DBG("      Address: %s\n", MY_UWB_ADDRESS);

  if (uwbConfigure(UWB, UwbRole::TAG, ANCHOR_UWB_NETWORK, MY_UWB_ADDRESS)) {
    DBG("[UWB] Configuration complete\n");
  } else {
    DBG("[UWB] Configuration failed\n");
  }
}

/*
  Poll UWB module - send data and parse responses
  Uses shared line reader from UwbReyax module
*/
static void pollUWB() {
  static uint32_t lastSend = 0;  // Last time we transmitted a packet
  static bool firstSend = true;   // Track first send after boot

  uint32_t now = millis();

  // ===== Send data packet: 3000ms in standby, 300ms during active runs =====
  uint32_t sendInterval = (runState == RunState::DISARMED) ? 3000 : 300;
  
  // On first send, wait for full interval (don't send immediately on boot)
  if (firstSend && isPaired) {
    lastSend = now;  // Initialize to current time
    firstSend = false;
    return;  // Skip first call to enforce interval
  }
  
  if (isPaired && now - lastSend >= sendInterval) {
    DBG("[UWB] Sending (runState=%d, interval=%lu, elapsed=%lu)\n", 
        (int)runState, (unsigned long)sendInterval, (unsigned long)(now - lastSend));
    lastSend = now;

    // Format start age using common function
    char ageStr[5];
    int32_t ageMs = -1;
    
    if (startTimestamp >= 0) {
      ageMs = (int32_t)(now - (uint32_t)startTimestamp);
      if (ageMs < 0) ageMs = 0;
      if (ageMs > 9999) ageMs = 9999;
      
      // Consume the start once so we send it once
      startTimestamp = -1;
      DBG("[UWB] Sent START age=%ld ms\n", (long)ageMs);
    }
    
    formatStartAgeField(ageMs, ageStr);

    // LEN must be 4 here because payload is exactly 4 ASCII characters.
    String cmd = "AT+TAG_SEND=4,";
    cmd += ageStr;

    DBG("[UWB] TAG_SEND payload='%s' len=4 cmd='%s'\n", ageStr, cmd.c_str());

    uwbSendAT(UWB, cmd, 500, true);
  }

  // ===== Read responses using shared line reader =====
  // NOTE (REYAX RYUW122 manual):
  // - Payload length max is 12 bytes
  // - Anchor vs Tag payload length delta must be <= 3 bytes to preserve ranging
  //
  // We intentionally keep Anchor→Tag commands compact (<= 5 chars) so they fit reliably
  // and keep the delta vs Tag→Anchor (fixed 4 bytes) within spec.
  // Therefore we ONLY support same-line parsing here (no multi-line continuation).
  if (uwbLineReader.poll()) {
    const String& line = uwbLineReader.getLine();
    DBG("[UWB] << %s\n", line.c_str());
    
    // Parse UWB commands from Anchor (format: +TAG_RCV=<len>,<payload>)
    if (line.indexOf("+TAG_RCV=") >= 0) {
      int idx = line.indexOf("+TAG_RCV=");
      String rest = line.substring(idx + 9);  // Skip "+TAG_RCV="
      rest.trim();
      
      // Parse: <len>,<payload>
      int comma = rest.indexOf(',');
      if (comma > 0) {
        int payloadLen = rest.substring(0, comma).toInt();
        String payload = rest.substring(comma + 1);
        payload.trim();
        
        // Debug: log what we received
        DBG("[UWB] Parsing command: len=%d, payload='%s' (len=%d)\n", 
            payloadLen, payload.c_str(), payload.length());
        
        // Only attempt parsing when payload is present on the same line.
        // Some modules will emit "+TAG_RCV=<len>," with an empty payload for longer messages.
        // We intentionally ignore those and require compact commands (<=5 chars).
        if (payload.length() > 0) {
          if (payload.length() >= payloadLen && payloadLen > 0) {
            payload = payload.substring(0, payloadLen);  // Take only expected length
          }
          
          UwbCommand cmd = UwbCommand::NONE;
          uint32_t param = 0;
          if (parseUwbCommand(payload, cmd, param)) {
            DBG("[UWB] Parsed command: cmd=%d, param=%lu\n", (int)cmd, (unsigned long)param);
            handleUwbCommand(cmd, param, now);
          } else {
            DBG("[UWB] Failed to parse command from payload: '%s'\n", payload.c_str());
          }
        }
      }
    }
    
    // Optional: parse distance if present
    int32_t parsedDist = -1;
    if (parseTagRcvDistance(line, parsedDist)) {
      uwb_distance_cm = parsedDist;
    }
    
    uwbLineReader.clear();
  }
}






// ================================================================================
// UWB Command Handling (Anchor → Tag)
// ================================================================================

static void handleUwbCommand(UwbCommand cmd, uint32_t param, uint32_t now) {
  RunState oldState = runState;
  
  switch (cmd) {
    case UwbCommand::ARM_COUNTDOWN:
      // Allow transition from DISARMED/WAIT_RESET, or update countdown if already in ARMED_COUNTDOWN
      if (runState == RunState::DISARMED || runState == RunState::WAIT_RESET) {
        runState = RunState::ARMED_COUNTDOWN;
        countdownEndMs = now + param;
        DBG("[UWB] ARM_COUNTDOWN: %lu ms (state: %d -> %d)\n", 
            (unsigned long)param, (int)oldState, (int)runState);
      } else if (runState == RunState::ARMED_COUNTDOWN) {
        // Update countdown time (periodic refresh from Anchor)
        countdownEndMs = now + param;
        DBG("[UWB] ARM_COUNTDOWN update: %lu ms remaining\n", (unsigned long)param);
      } else {
        DBG("[UWB] ARM_COUNTDOWN ignored (current state: %d)\n", (int)runState);
      }
      break;
      
    case UwbCommand::GO:
      if (runState == RunState::ARMED_COUNTDOWN) {
        runState = RunState::ARMED_RUNNING;
        DBG("[UWB] GO command received (state: %d -> %d)\n", 
            (int)oldState, (int)runState);
      } else {
        DBG("[UWB] GO ignored (current state: %d, expected ARMED_COUNTDOWN)\n", (int)runState);
      }
      break;
      
    case UwbCommand::RESET:
      runState = RunState::DISARMED;
      countdownEndMs = 0;
      // Re-arm start detection and reset crossing state
      startArmed = true;
      startCrossingDetected = false;
      showingCelebration = false;  // Stop celebration animation
      startTimestamp = -1;
      belowConsec = 0;
      aboveConsec = ABOVE_CONSEC_REQUIRED;
      // Return to standby animation if not in pairing/OTA
      if (powerState == PowerState::AWAKE_STANDBY || powerState == PowerState::AWAKE_RUNNING) {
        powerState = PowerState::AWAKE_STANDBY;
      }
      DBG("[UWB] RESET command received (state: %d -> %d)\n", 
          (int)oldState, (int)runState);
      break;
      
    default:
      DBG("[UWB] Unknown command: %d\n", (int)cmd);
      break;
  }
}

// ================================================================================
// OTA FUNCTIONS
// ================================================================================

static const char* OTA_HOSTNAME = "sprint-tag";
static const char* OTA_PASSWORD = "U";

/*
  Start WiFi and OTA for firmware updates
  Stops BLE advertising during OTA.
  NOTE: UWB is not explicitly stopped here; it's simply not used during OTA_MODE loop.
*/
void startWiFiAndOTA() {
  OtaConfig config = {};
  config.hostname = OTA_HOSTNAME;
  config.password = OTA_PASSWORD;
  config.wifiSsid = WIFI_SSID;
  config.wifiPass = WIFI_PASS;
  config.enableApFallback = false;  // Tag: STA only
  config.apSsidPrefix = nullptr;
  config.apPassword = nullptr;
  config.onStart = []() {
    showStatusPixel(CRGB::Blue);  // Visual cue that OTA started
  };
  config.stopBleCallback = []() {
    // Stop BLE (not needed during OTA)
    if (bleServer) {
      bleServer->stopAdvertising();
      NimBLEDevice::deinit(false);
    }
  };
  
  if (otaStart(config)) {
    powerState = PowerState::OTA_MODE;  // Loop will now run OTA handler
    showStatusPixel(CRGB::Blue);
    DBG("[OTA] Ready\n");
  } else {
    DBG("[OTA] Start failed\n");
  }
}

// ================================================================================
// SERIAL INITIALIZATION
// ================================================================================

/*
  Initialize serial debug output (if DIAG_VISUAL_ONLY is off).
  Helpful for debugging over USB.
*/
static void initSerial() {
#if !DIAG_VISUAL_ONLY
#if (DEBUG_MODE == 1)
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 1500) delay(10);
  Serial.println("\n\n[SERIAL] Ready\n");
#endif
#endif
}

#if (DEBUG_MODE == 2) && !DIAG_VISUAL_ONLY
static void startWebDebug() {
  if (g_webDbgStarted) return;

  // Build a UNIQUE AP SSID so you can debug multiple ESP32s without confusion
  uint8_t mac[6];
  WiFi.macAddress(mac);

  char apSsid[40];
  snprintf(apSsid, sizeof(apSsid), "sprint-tag-debug-%02X%02X%02X", mac[3], mac[4], mac[5]);

  // Optional: set a password (8+ chars). Leave nullptr for open AP.
  const char* apPass = "debugdebug";  // change or set to nullptr for open

  // --- AP + STA mode ---
  WiFi.mode(WIFI_AP_STA);

  // Start AP for direct-connect fallback
  if (apPass && strlen(apPass) >= 8) {
    WiFi.softAP(apSsid, apPass);
  } else {
    WiFi.softAP(apSsid); // open
  }

  // Start STA connection to your home Wi-Fi (from secrets.h)
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  // Give STA a short chance to connect (don’t stall forever)
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - t0) < 3500) {
    delay(50);
  }

  // mDNS so you can do http://<name>.local/log on your LAN
  const char* mdnsName = "sprint-tag-debug";
  if (MDNS.begin(mdnsName)) {
    // Optional: advertise HTTP
    MDNS.addService("http", "tcp", 80);
  }

  // Start web + logger
  sbLogBegin(dbgServer, "sprint-tag");  // adds /log and /log/buf, WS on :81
  dbgServer.begin();
  sbLogEnableSerial(false);            // ensure Serial is not used in DEBUG_MODE=2
  sbLogSetMinLevel(SBLogLevel::Debug);

  g_webDbgStarted = true;

  // Report both ways to reach it
  IPAddress apIP = WiFi.softAPIP();
  DIAGI("WEBDBG", "AP SSID: %s", apSsid);
  DIAGI("WEBDBG", "AP IP  : %s  -> http://%s/log", apIP.toString().c_str(), apIP.toString().c_str());

  if (WiFi.status() == WL_CONNECTED) {
    IPAddress staIP = WiFi.localIP();
    DIAGI("WEBDBG", "STA IP : %s  -> http://%s/log", staIP.toString().c_str(), staIP.toString().c_str());
    DIAGI("WEBDBG", "mDNS   : http://%s.local/log", mdnsName);
  } else {
    DIAGI("WEBDBG", "STA not connected (yet). AP direct-connect still works.");
  }
}
#endif


// ================================================================================
// SETUP - ONE-TIME INITIALIZATION
// ================================================================================

void setup() {
  // Initialize Serial
  initSerial();
#if (DEBUG_MODE == 2) && !DIAG_VISUAL_ONLY
  startWebDebug();
#endif

  DBG("\n================================================================================\n");
  DBG("Sprint Timer - TAG BEACON v2.0 (UWB Communication Only)\n");
  DBG("================================================================================\n\n");

  // Initialize FastLED (tell FastLED which LEDs you have and on which pin)
  FastLED.addLeds<WS2812B, PIN_WS2812, GRB>(leds, NUM_LEDS);
  FastLED.setDither(false);
  FastLED.setBrightness(200);
  FastLED.clear();
  FastLED.show();

  // Quick "I'm alive" indicator (dim blue dot)
  showStatusPixel(CRGB(0, 60, 180));  // dim blue dot appears almost instantly

  // Button pin (active-low)
  pinMode(PIN_OTA_BTN, INPUT_PULLUP);

  // ADC attenuation setting (not used in shown code, but likely for battery sensing elsewhere)
  analogSetAttenuation(ADC_11db);



#if 1  // UWB address / pairing config
  // Decide how we get UWB settings:
  // - Debug fixed settings (no pairing)
  // - Or: derive our UWB address from MAC and load pairing from NVS
  if (DEBUG_FIXED_UWB) {
    // Use fixed debug config – no BLE pairing/NVS required
    strncpy(MY_UWB_ADDRESS, DEBUG_TAG_ADDRESS, sizeof(MY_UWB_ADDRESS) - 1);
    strncpy(ANCHOR_UWB_NETWORK, DEBUG_UWB_NETWORK, sizeof(ANCHOR_UWB_NETWORK) - 1);
    strncpy(ANCHOR_UWB_ADDRESS, DEBUG_ANCHOR_ADDRESS, sizeof(ANCHOR_UWB_ADDRESS) - 1);

    MY_UWB_ADDRESS[sizeof(MY_UWB_ADDRESS) - 1] = '\0';
    ANCHOR_UWB_NETWORK[sizeof(ANCHOR_UWB_NETWORK) - 1] = '\0';
    ANCHOR_UWB_ADDRESS[sizeof(ANCHOR_UWB_ADDRESS) - 1] = '\0';

    isPaired = true;  // force "paired" so configureUWB() will run

    DBG("[DEBUG] Using FIXED UWB config\n");
    DBG("        My Addr : %s\n", MY_UWB_ADDRESS);
    DBG("        Network : %s\n", ANCHOR_UWB_NETWORK);
    DBG("        Anchor  : %s\n", ANCHOR_UWB_ADDRESS);
  } else {
    // Normal behavior: derive address from MAC + load pairing from NVS
    uint8_t mac[6];
    WiFi.macAddress(mac);
    snprintf(MY_UWB_ADDRESS, sizeof(MY_UWB_ADDRESS),
             "TAG%02X%02X%02X", mac[3], mac[4], mac[5]);
    DBG("[UWB] My Address: %s\n", MY_UWB_ADDRESS);

    // Read pairing info from NVS
    prefs.begin("sprint-tag", true);
    isPaired = prefs.getBool("paired", false);

    if (isPaired) {
      String net = prefs.getString("uwb_network", "");
      String addr = prefs.getString("anchor_addr", "");

      strncpy(ANCHOR_UWB_NETWORK, net.c_str(), sizeof(ANCHOR_UWB_NETWORK) - 1);
      strncpy(ANCHOR_UWB_ADDRESS, addr.c_str(), sizeof(ANCHOR_UWB_ADDRESS) - 1);

      ANCHOR_UWB_NETWORK[sizeof(ANCHOR_UWB_NETWORK) - 1] = '\0';
      ANCHOR_UWB_ADDRESS[sizeof(ANCHOR_UWB_ADDRESS) - 1] = '\0';

      DBG("[PAIRING] Loaded from NVS:\n");
      DBG("          Network: %s\n", ANCHOR_UWB_NETWORK);
      DBG("          Anchor : %s\n", ANCHOR_UWB_ADDRESS);
    } else {
      DBG("[PAIRING] Not paired yet\n");
    }
    prefs.end();
  }
#endif

  // Determine boot mode (normal vs OTA-on-boot)
  bool bootOTA = false;
  uint32_t btnPressStart = millis();

  // If button is held during boot, measure hold duration
  if (digitalRead(PIN_OTA_BTN) == LOW) {
    while (digitalRead(PIN_OTA_BTN) == LOW && (millis() - btnPressStart) < 5500) {
      delay(10);
    }
    uint32_t pressDuration = millis() - btnPressStart;

    if (pressDuration >= 5000) {
      bootOTA = true;
      DBG("[BOOT] Button ≥5s -> OTA mode\n");
    }
  } else {
    DBG("[BOOT] Normal boot -> standby\n");
    powerState = PowerState::AWAKE_STANDBY;
  }

  // Enter OTA mode if requested
  if (bootOTA) {
    startWiFiAndOTA();
    return;
  }
  delay(50);

  // TOF Sensor init
  Wire.begin(I2C_SDA, I2C_SCL);
  DBG("[TOF] Initializing...\n");

  // SparkFun VL53L1X library returns 0 on success
  if (tof.begin() != 0) {
    DBG("[TOF] ERROR: Not detected\n");
    showStatusPixel(CRGB::Red);
    delay(1000);
  } else {
    tof.startRanging();
    tof.setDistanceModeShort();
    tof.setTimingBudgetInMs(20);
    DBG("[TOF] Ready\n");
  }

  // UWB Module init (UART)
  UWB.begin(UWB_BAUD, SERIAL_8N1, UWB_RX, UWB_TX);

  if (!uwbSync(UWB)) {
    DBG("[UWB] ERROR: No response\n");
  } else {
    if (isPaired) {
      // Configure with saved network settings
      configureUWB();
    } else {
      // Default config (will be reconfigured after pairing)
      uwbSendAT(UWB, "AT+MODE=0", 1000);
      DBG("[UWB] Default config (not paired)\n");
    }
  }

  // BLE for pairing (always started in this code)
  startBLE();

  // Boot complete indicator (blue dot)
  FastLED.clear();
  leds[XY(0, 0)] = CRGB(0, 80, 200);
  FastLED.show();
  delay(100);


  // Initialize state
  tBoot = millis();
  startArmed = true;
  prevStartTriggered = false;
  startCrossingDetected = false;
  showingCelebration = false;

  DBG("\n[BOOT] Setup complete. State: %d\n\n", (int)powerState);
}

// ================================================================================
// LOOP - MAIN PROGRAM LOOP
// ================================================================================

void loop() {
  uint32_t now = millis();
#if (DEBUG_MODE == 2) && !DIAG_VISUAL_ONLY
  dbgServer.handleClient();
  sbLogLoop();
#endif

  // ========================================================================
  // OTA MODE
  // ========================================================================
  // In OTA_MODE we do almost nothing else: keep OTA responsive and animate LEDs.
  if (powerState == PowerState::OTA_MODE) {
    otaHandle();  // Processes incoming OTA packets
    ledsOTAPulse(now);    // Visual feedback during OTA
    FastLED.show();
    delay(10);
    return;
  }



  // ========================================================================
  // PAIRING MODE
  // ========================================================================
  // In pairing mode we show the purple animation and periodically update BLE status.
  if (powerState == PowerState::PAIRING_MODE) {
    ledsPairingMode(now);
    FastLED.show();

    static uint32_t lastBLEUpdate = 0;
    if (now - lastBLEUpdate >= 1000) {
      lastBLEUpdate = now;
      updateBLEStatus();
    }

    delay(20);
    return;
  }

  // ========================================================================
  // AWAKE MODES - Normal operation
  // ========================================================================

  // Button handling (short press vs long press)
  // Long press (>=5s): enter OTA mode immediately
  // Short press (<5s): currently only prints "[BUTTON] <5s -> sleep" (no actual sleep)
  static uint32_t btnPressStart = 0;
  static bool btnWasPressed = false;
  bool btnPressed = (digitalRead(PIN_OTA_BTN) == LOW);

  if (btnPressed && !btnWasPressed) {
    btnPressStart = now;
  } else if (btnPressed && btnWasPressed) {
    if (now - btnPressStart >= 5000) {
      DBG("[BUTTON] ≥5s -> OTA\n");
      startWiFiAndOTA();
      return;
    }
  } else if (!btnPressed && btnWasPressed) {
    if (now - btnPressStart < 5000) {
      DBG("[BUTTON] <5s -> sleep\n");
    }
  }
  btnWasPressed = btnPressed;

  // TOF reading (pull latest distance measurement if available)
  if (tof.checkForDataReady()) {
    int dist_mm = tof.getDistance();
    tof.clearInterrupt();
    tof_cm = (int32_t)(dist_mm / 10);  // Convert mm -> cm
  }

  // UWB communication (all timing data via UWB)
  pollUWB();

  // ========================================================================
  // START DETECTION LOGIC
  // ========================================================================
  // Goal: detect when someone crosses the start line by noticing a distance "drop"
  // compared to baseline (no one in front of sensor).
  bool startTriggered = false;

  if (tof_cm > 0) {
    uint16_t cur_cm = (uint16_t)tof_cm;
    if (cur_cm > BASELINE_MAX_CM) cur_cm = BASELINE_MAX_CM;

    // Establish baseline once when we first get a valid reading
    if (baseline_cm == 0) {
      baseline_cm = cur_cm;
      DBG("[TOF] Baseline: %d cm\n", baseline_cm);
    }

    // How much closer something is compared to baseline
    const uint16_t drop_cm = (baseline_cm > cur_cm) ? (baseline_cm - cur_cm) : 0;

    // Check for significant drop (person has entered sensor view)
    // Only detect if armed AND no crossing has been detected yet (wait for RESET to re-arm)
    if (cur_cm >= MIN_ABS_CM && drop_cm >= MIN_DROP_CM) {
      if (startArmed && !startCrossingDetected) {
        belowConsec++;
        lastTriggerDetectionMs = now;

        // Once we've seen enough consecutive "drop" frames, trigger the start
        if (belowConsec >= BELOW_CONSEC_REQUIRED) {
          // START TRIGGERED
          startTriggered = true;
          startArmed = false;  // Disarm until RESET command received
          aboveConsec = 0;     // Reset re-arm counter
          powerState = PowerState::AWAKE_RUNNING;
          DBG("[START] TRIGGERED! drop=%d cm\n", drop_cm);
        }
      }
      // If already triggered or crossing detected, ignore further TOF readings
    } else {
      // No significant drop this frame (runner is not in front of sensor)
      if (belowConsec > 0) belowConsec--;
      // NOTE: Re-arming is now ONLY done via RESET command from Anchor (see handleUwbCommand)
    }
  }

  // Handle start edge (trigger only on rising edge: false -> true)
  // Only valid during ARMED_RUNNING state (synchronized with Anchor)
  // Only process first crossing - ignore subsequent crossings until RESET
  if (startTriggered && !prevStartTriggered) {
    if (runState == RunState::ARMED_RUNNING && !startCrossingDetected) {
      tStartTriggeredTime = now;
      startTimestamp = now;  // Will be sent via UWB in next poll
      startCrossingDetected = true;  // Mark crossing as detected (prevents multiple crossings)
      showingCelebration = true;  // Start celebration animation (persists until RESET)

      DBG("\n========================================\n");
      DBG("[START] Runner crossed start line!\n");
      DBG("[START] TOF: %ld cm | UWB dist: %ld cm\n",
          (long)tof_cm, (long)uwb_distance_cm);
      DBG("[START] Timestamp: %lu ms\n", (unsigned long)startTimestamp);
      DBG("========================================\n\n");
    } else {
      if (startCrossingDetected) {
        // Ignore subsequent crossings until RESET
        DBG("[START] Ignored crossing (already detected, waiting for RESET)\n");
      } else {
        // Ignore crossing events when not in ARMED_RUNNING state
        DBG("[START] Ignored crossing (not in ARMED_RUNNING state)\n");
      }
    }
  }

  // Removed duplicate "[START] Re-armed" log - re-arming is already logged above when it happens

  prevStartTriggered = startTriggered;

  // ========================================================================
  // LED DISPLAY
  // ========================================================================
  // LEDs reflect the current powerState AND runState (synchronized with Anchor)
  // Priority: OTA/PAIRING > Celebration (persists until RESET) > RunState > PowerState
  
  if (powerState == PowerState::OTA_MODE) {
    ledsOTAPulse(now);
  } else if (powerState == PowerState::PAIRING_MODE) {
    ledsPairingMode(now);
  } else if (showingCelebration) {
    // Show celebration animation continuously until RESET command received
    // This persists from start crossing until finish beacon sends RESET
    ledRainbow(leds, now);
  } else {
    // Normal operation: use RunState for synchronized animations
    switch (runState) {
      case RunState::ARMED_COUNTDOWN:
        ledsFire(now);  // Fire animation during countdown
        break;
      case RunState::ARMED_RUNNING:
        ledsGreenWaves(now);  // Green during running
        break;
      case RunState::DISARMED:
      case RunState::WAIT_RESET:
      default:
        // Standby animation when disarmed
        ledsStandby(now);
        break;
    }
    
    // Debug: log state changes for LED animation
    static RunState lastLedState = RunState::DISARMED;
    if (runState != lastLedState) {
      DBG("[LED] State changed: %d -> %d\n", (int)lastLedState, (int)runState);
      lastLedState = runState;
    }
  }

  FastLED.show();

  // ========================================================================
  // DEBUG OUTPUT
  // ========================================================================
  // Periodic snapshot of key state variables.
  static uint32_t lastDbg = 0;
  if (now - lastDbg >= 1000) {
    lastDbg = now;
    // NOTE: The format string includes "batt=%d%%" but no battery value is passed here,
    // so this print line is currently inconsistent with its arguments.
    DBG("[DBG] t=%lu state=%d runState=%d paired=%d armed=%d tof=%ld uwb=%ld below=%u above=%u\n",
        (unsigned long)now, (int)powerState, (int)runState, (int)isPaired, (int)startArmed,
        (long)tof_cm, (long)uwb_distance_cm,
        (unsigned)belowConsec, (unsigned)aboveConsec);
  }

  delay(2);  // Small delay to reduce CPU usage / smooth timing
}

/*
  ================================================================================
  END OF TAG BEACON FIRMWARE (UWB Communication Only)
  ================================================================================
  
  COMMUNICATION ARCHITECTURE:
  - BLE: Pairing and configuration ONLY
  - UWB: Timing-related data (start events) is sent via AT+TAG_SEND in this code
  - NO ESP-NOW (completely removed)
  
  PAIRING FLOW:
  1. User opens app → connects to Anchor via BLE
  2. User taps "Add Tag" → app scans for Tags
  3. App reads Tag's UWB address from BLE_UWB_INFO_UUID
  4. App writes Anchor's network config to BLE_NETWORK_CFG_UUID
  5. Tag saves config and configures UWB module
  6. Tag confirms pairing (green flash)
  7. All subsequent data flows via UWB
  
  UWB DATA PACKET (sent every ~300ms when paired):
  - CURRENTLY: a 4-character ASCII "start age" field (0000..9999) or "-001" (no start)
  - (Distance/battery fields are described elsewhere, but are not implemented in pollUWB() yet.)
  
  ================================================================================
*/
