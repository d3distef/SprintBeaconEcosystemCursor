/*
  ================================================================================
  Sprint Timer - ANCHOR BEACON (Finish Gate)
  ESP32-S3 Zero - Firmware v2.0
  ================================================================================
  
  PURPOSE (plain-English):
  This device is the *finish line* for sprint timing.
  - It can talk to a phone app over Bluetooth (BLE).
  - It can also listen to "Tag" beacons over UWB (Ultra-Wideband radio).
  - When someone crosses the finish line, it uses a distance sensor (TOF)
    to detect them and then calculates the total sprint time.

  COMMUNICATION ARCHITECTURE:
  - BLE: Mobile app connection for control and data retrieval
  - UWB: ALL timing data communication with Tag beacons
  - NO ESP-NOW (removed completely)

  FEATURES (what this firmware actually does):
  - BLE connection to mobile app for control and data display
  - TOF sensor for optical finish detection (no beam-break required)
  - UWB-only communication with Tag beacons for all timing data
  - Receives Tag start events via UWB (NOTE: battery status is NOT actually
    decoded/stored in this code yet, even though some comments mention it)
  - LED animations for visual feedback
  - OTA firmware updates (wireless firmware update over WiFi)
  - Mode 1: App-triggered random delay (reaction time testing)
  - Mode 2: Tag-triggered start (full sprint timing)

  HARDWARE:
  - ESP32-S3 Zero/Mini (main computer)
  - VL53L1X TOF sensor (I2C) for finish line detection
  - REYAX UWB module (UART) for receiving Tag start messages and getting
    an estimated distance reading (distance value is reported by the module)
  - WS2812 8x8 LED matrix for status display
  - Momentary button for OTA (and potentially sleep/wake in future)

  PAIRING PROCESS (high-level concept):
  The idea is: the phone app helps pair Tags and Anchor by configuring their
  UWB settings. This code does not show the full pairing logic; it only
  assumes UWB settings are already known (either fixed debug values or derived).

  UWB PROTOCOL (CORRECTED TO MATCH CODE — code wins):
  - Tag sends a UWB message frequently (comment says every 300ms, but this
    file does not enforce/verify that interval).
  - The REYAX module reports received messages as text lines like:
      +ANCHOR_RCV=<tagAddr>,<len>,<data>,<distance>
  - In THIS firmware:
      * <data> is expected to contain a 4-character ASCII field:
          - "0000".."9999" meaning "start age in milliseconds"
          - "-001" meaning "no start event"
        (So: payload is 4 ASCII characters, not a binary 2+4 byte packet.)
      * The distance is NOT inside the payload here; it is parsed from the
        separate distance field the REYAX module provides in the +ANCHOR_RCV line.
  - Anchor sends traffic back to Tag only as a simple "PING" in this code
    (it does NOT send distance measurements back as structured data).

  ================================================================================
*/

// =================== Configuration Switches ===================
// DEBUG_MODE behavior:
// 0 = NO serial output, NO web output (all debug logging disabled)
// 1 = Serial debugging ON, Web debugging OFF
// 2 = Serial debugging OFF, Web debugging ON (logs available at /log and /log/buf, websocket on :81)
#define DEBUG_MODE 2

#define FASTLED_RMT_MAX_CHANNELS 1
#define FASTLED_ESP32_FLASH_LOCK 1
#include "driver/rtc_io.h"

#include <WiFi.h>
#include <ArduinoOTA.h>
#include <NimBLEDevice.h>
#include <FastLED.h>
#include "../common/secrets.h" // WiFi credentials for OTA
#include <Wire.h>
#include <SparkFun_VL53L1X.h>
#include "driver/gpio.h"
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
#if (DEBUG_MODE == 2)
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
// Plain-English: while you're developing, this forces a known UWB network + address.
// In production you might generate an address from the ESP32's MAC instead.
static const bool DEBUG_FIXED_UWB = true;  // <-- flip to false later if you auto-config Anchor

static const char DEBUG_ANCHOR_ADDRESS[] = "ANCH0001";
static const char DEBUG_NETWORK_ID[] = "REYAX123";
static const char DEBUG_TAG_ADDRESS[] = "TAG00001";  // Plain-English: which Tag we "PING"

// =================== Hardware Pin Definitions ===================
// These are the ESP32 pins connected to your hardware.

// LED Matrix
static const int PIN_LEDS = 6;
static const int NUM_LEDS = 64;  // 8x8 = 64 LEDs total

// User Input
static const int PIN_BTN = 8;  // button pin (active LOW with pull-up)


// I2C Bus (TOF Sensor)
// Plain-English: I2C is a 2-wire communication bus.
// SDA/SCL are the two wires used to talk to the TOF distance sensor.
#define I2C_SDA 10
#define I2C_SCL 11

// UART (UWB Module)
// Plain-English: UART is a serial link (TX/RX wires).
// ESP32 talks to the UWB module using these pins.
static const int UWB_RX = 44;
static const int UWB_TX = 43;
static const int UWB_BAUD = 115200;

// =================== Objects ===================
// These are software "handles" to the physical devices.
SFEVL53L1X tof;          // TOF sensor object
HardwareSerial UWB(1);   // a second serial port on the ESP32 (Serial1)
CRGB leds[NUM_LEDS];     // the LED matrix pixel array

// =================== OTA Configuration ===================
// OTA = "Over The Air" firmware update (wireless update).
static const char* OTA_HOSTNAME = "Anchor_Beacon";
static const char* OTA_PASSWORD = "U";
static bool gOTA = false;  // becomes true once OTA has been started

// =================== BLE Configuration ===================
// BLE uses "Services" and "Characteristics" (think: folders and fields the app reads/writes).
// UUIDs are just unique IDs so the app can find the right BLE service/fields.
#define UUID_SERVICE "b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0a1"
#define UUID_CHAR_STATUS "b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0b2"
#define UUID_CHAR_CONTROL "b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0c3"
#define UUID_CHAR_RANGE "b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0d4"
#define UUID_CHAR_SPRINT "b8c7f3f4-4b9f-4a5b-9c39-36c6b4c7e0f6"

static NimBLEServer* bleServer = nullptr;
static NimBLEService* bleService = nullptr;
static NimBLECharacteristic* chStatus = nullptr;  // app reads status JSON from here
static NimBLECharacteristic* chControl = nullptr; // app writes commands here
static NimBLECharacteristic* chRange = nullptr;   // app reads/receives distance here
static NimBLECharacteristic* chSprint = nullptr;  // app reads/receives sprint time here
static NimBLEAdvertising* bleAdv = nullptr;
static volatile bool bleClientConnected = false;  // true when phone is connected

// =================== Timing State ===================
// Plain-English: The device uses a "state machine" so it knows what phase it is in.
enum class Phase : uint8_t {
  STANDBY,    // Idle, waiting for arm command or Tag start
  ARMED,      // App requested a run (AUTO mode) and a random delay is underway
  COUNTDOWN,  // (In this version, COUNTDOWN exists but timing uses the same target as ARMED)
  RUNNING,    // Sprint in progress (we have a start time and are waiting for finish)
  FINISHED    // Sprint completed (show result briefly then return to standby)
};

enum class PowerState : uint8_t {
  AWAKE_STANDBY,  // Awake and ready
  AWAKE_RUNNING,  // Sprint in progress
  OTA_MODE        // Firmware update in progress (WiFi + OTA handler active)
};

// StartMode is what decides how the sprint begins.
enum class StartMode : uint8_t {
  TAG_START = 0,  // Start time is received from Tag over UWB
  AUTO_START = 1  // Start time is the moment the random delay ends on the Anchor
};

static StartMode startMode = StartMode::AUTO_START;  // default

static Phase phase = Phase::STANDBY;
static PowerState powerState = PowerState::AWAKE_STANDBY;
static uint32_t tPhaseStart = 0;       // when current phase began
static uint32_t runStartMs = 0;        // sprint start time
static uint32_t sprintMs = 0;          // final sprint duration
static uint32_t countdownTargetMs = 0; // the time when random delay ends
static const uint32_t COUNTDOWN_MIN_MS = 2000;
static const uint32_t COUNTDOWN_MAX_MS = 5000;

static volatile bool armRequested = false; // set when app asks to arm (AUTO mode)

// =================== TOF Detection Configuration ===================
// Plain-English: We measure distance at the finish line. If distance drops suddenly
// (someone steps in front), that counts as a finish.
static const uint16_t BASELINE_MAX_CM = 183;  // cap baseline at 6 feet
static const uint8_t BELOW_CONSEC_REQUIRED = 2; // require 2 consistent "near" reads to confirm finish
static const uint8_t ABOVE_CONSEC_REQUIRED = 2; // currently not actively used for gating in this version
static const uint16_t MIN_ABS_CM = 1;          // ignore impossible 0/negative readings
static const uint16_t MIN_DROP_CM = 10;        // how much distance must drop to count as "someone crossed"

static uint16_t baseline_cm = 0;      // what "normal empty lane distance" is
static uint8_t belowConsec = 0;       // how many consecutive "near" reads we've seen
static uint8_t aboveConsec = ABOVE_CONSEC_REQUIRED;
static bool nearArmed = true;         // used as a gate to allow finish detection
static uint32_t runIgnoreUntilMs = 0; // short delay after start so we don't false-trigger

static int32_t tof_cm = -1;           // current TOF reading (centimeters)

// =================== UWB Configuration ===================
// Our UWB configuration (in debug mode this is fixed; otherwise it can be derived)
char MY_UWB_ADDRESS[16] = "ANCH0001";
char MY_UWB_NETWORK[16] = "REYAX123";

// Known Tags (can support multiple tags)
struct TagInfo {
  char address[16];       // Tag ID string
  int32_t distance_cm;    // distance value reported by UWB module (not payload)
  int32_t lastStartAge;   // most recent start age seen (ms). -1 means "no start"
  uint32_t lastRxTime;    // last time we heard from this tag
  bool active;            // slot is in use
};

static const int MAX_TAGS = 4;
static TagInfo tags[MAX_TAGS];
static int activeTagCount = 0; // NOTE: increments when new tag is seen; does not decrement in this code

// Tag expiry: if TAG_EXPIRE_MS > 0, tags inactive for this duration are removed
// Set to 0 to disable (default behavior: tags never expire)
#define TAG_EXPIRE_MS 0  // 0 = disabled, or set to milliseconds (e.g., 30000 for 30s)

// UWB receive state
static uint32_t tagStartReceivedMs = 0;  // when we received a start (estimated absolute time)
static bool tagStartPending = false;     // a new start is waiting to be handled

// =================== Button State ===================
// NOTE: btnPressAt is declared but not used by the current code.
static uint32_t btnPressAt = 0;

// Debug macros are now in Diag.h (unified facade)
// Use DIAGD, DIAGI, DIAGW, DIAGE instead of dbgD, dbgI, dbgW, dbgE

// ================================================================================
// LED ANIMATION FUNCTIONS (using common module)
// ================================================================================
// LED functions are now in LedMatrix8x8 module
// Wrapper functions for backward compatibility with existing code

inline uint16_t XY(uint8_t x, uint8_t y) { return ledXY(x, y); }
inline uint16_t XYc(uint8_t x, uint8_t y) { return ledXYc(x, y); }
void showStatusPixel(const CRGB& color) { ledShowStatusPixel(leds, color); }
void ledsStandby(uint32_t now) { ledStandby(leds, now); }
void ledsFire(uint32_t now) { ledFire(leds, now); }
void ledsGreenWaves(uint32_t now) { ledGreenWaves(leds, now); }
void ledsRainbow(uint32_t now) { ledRainbow(leds, now); }
void ledsOTAPulse(uint32_t now) { ledOTAPulse(leds, now); }
void ledsChargingRings(uint32_t now, uint8_t pct) { ledChargingRings(leds, now, pct); }
void ledsFullyCharged(uint32_t now) { ledFullyCharged(leds, now); }

// ================================================================================
// BLE CALLBACKS AND FUNCTIONS
// ================================================================================
// Plain-English: These classes run automatically when the phone connects/disconnects,
// or when the phone writes a command to the device.

class SvrCB : public NimBLEServerCallbacks {
public:
  void onConnect(NimBLEServer* s) {
    (void)s;
    bleClientConnected = true;
    DIAGI("BLE", "Client connected");
  }
  void onConnect(NimBLEServer* s, ble_gap_conn_desc* /*desc*/) {
    onConnect(s);
  }
  void onDisconnect(NimBLEServer* s) {
    bleClientConnected = false;
    DIAGI("BLE", "Client disconnected");
    if (s) s->startAdvertising(); // start advertising again so the phone can reconnect
  }
};

class CtrlCB : public NimBLECharacteristicCallbacks {
public:
  // These two overloads are used depending on NimBLE version.
  void onWrite(NimBLECharacteristic* c) {
    handleWrite(c);
  }
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& /*ci*/) {
    handleWrite(c);
  }

private:
  // Plain-English: The app writes text (JSON-like) into CONTROL.
  // We search that text for "mode" or "arm".
  void handleWrite(NimBLECharacteristic* c) {
    if (!c) return;

    std::string v = c->getValue();
    DIAGD("BLE", "CONTROL write (%u bytes): %s", (unsigned)v.size(), v.c_str());

    // ---------- MODE TOGGLE ----------
    // Plain-English: If the app says "mode":"auto" we use the random-delay start.
    // If it says "mode":"tag" we wait for a Tag to tell us the start time.
    if (v.find("\"mode\"") != std::string::npos) {
      if (v.find("auto") != std::string::npos) {
        startMode = StartMode::AUTO_START;
      } else if (v.find("tag") != std::string::npos) {
        startMode = StartMode::TAG_START;
      }

      // Send an acknowledgement back to the app on STATUS.
      if (chStatus) {
        char js[160];
        snprintf(js, sizeof(js),
                 "{\"ack\":\"mode\",\"start_mode\":%u}",
                 (unsigned)startMode);
        bleSetValueString(chStatus, js);
        bleNotifyIfConnected(chStatus, bleClientConnected);
      }
      return;
    }

    // ---------- ARM (AUTO-START ONLY) ----------
    // Plain-English: "arm" means: get ready to start timing.
    // In AUTO mode, arming starts the random delay.
    bool shouldArm = false;
    if (v.find("\"arm\"") != std::string::npos) {
      // treat any "arm":1 or "arm":true as request
      if (v.find(":1") != std::string::npos || v.find("true") != std::string::npos) {
        shouldArm = true;
      }
    }

    if (shouldArm && startMode == StartMode::AUTO_START) {
      armRequested = true;

      // Send ACK so the app knows we received the command.
      if (chStatus) {
        char js[160];
        const uint32_t now = millis();
        snprintf(js, sizeof(js),
                 "{\"ack\":\"arm\",\"t_ms\":%lu,\"phase\":%u,\"start_mode\":%u}",
                 (unsigned long)now, (unsigned)phase, (unsigned)startMode);
        bleSetValueString(chStatus, js);
        bleNotifyIfConnected(chStatus, bleClientConnected);
      }
    }
  }
};

static void startBLE() {
  DIAGI("BLE", "Initializing...");

  // Plain-English: This sets the BLE device name the phone sees.
  NimBLEDevice::init("Anchor_Beacon");

  bleServer = NimBLEDevice::createServer();
  bleServer->setCallbacks(new SvrCB());

  bleService = bleServer->createService(UUID_SERVICE);

  // STATUS characteristic: app reads + receives notifications of status JSON.
  chStatus = bleCreateCharacteristic(bleService, UUID_CHAR_STATUS,
    NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);

  // CONTROL characteristic: app writes commands here.
  chControl = bleCreateCharacteristic(bleService, UUID_CHAR_CONTROL,
    NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  chControl->setCallbacks(new CtrlCB());

  // RANGE characteristic: a simple distance value (unsigned 16-bit).
  chRange = bleCreateCharacteristic(bleService, UUID_CHAR_RANGE,
    NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);

  // SPRINT characteristic: sprint time in milliseconds (unsigned 32-bit).
  chSprint = bleCreateCharacteristic(bleService, UUID_CHAR_SPRINT,
    NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);

  // Set initial values so the app doesn't see "empty" fields on connect.
  bleSetValueString(chStatus, "{\"boot\":true}");
  bleSetValueUint16(chRange, 0xFFFF);  // 0xFFFF = unknown distance
  bleSetValueUint32(chSprint, 0);

  bleService->start();

  // Start advertising so phones can discover the device.
  bleAdv = NimBLEDevice::getAdvertising();
  bleStartAdvertising(bleAdv, UUID_SERVICE);

  DIAGI("BLE", "Started advertising");
}

// ================================================================================
// UWB MODULE FUNCTIONS (using common module)
// ================================================================================
// UWB functions are now in UwbReyax module
// Wrapper functions and Anchor-specific logic below

// UWB line reader instance
static UwbLineReader uwbLineReader(UWB, 256);

// Plain-English: configure this device as an "ANCHOR" on the desired UWB network.
static void initUWB() {
  DIAGI("UWB", "Initializing as ANCHOR...");

  if (uwbConfigure(UWB, UwbRole::ANCHOR, MY_UWB_NETWORK, MY_UWB_ADDRESS)) {
    DIAGI("UWB", "Configuration complete");
    DIAGI("UWB", "      Network: %s", MY_UWB_NETWORK);
    DIAGI("UWB", "      Address: %s", MY_UWB_ADDRESS);
    } else {
    DIAGE("UWB", "Configuration failed");
  }
}

// Plain-English: parse a single "+ANCHOR_RCV=..." line and update Tag state.
static void handleAnchorRcv(const String& line) {
  AnchorRcv parsed = ::parseAnchorRcv(line);  // Use module function
  if (!parsed.valid) {
    return;
  }

  DIAGD("UWB", "Tag %s len=%d data='%s' dist=%d cm", 
       parsed.tagAddr.c_str(), parsed.payloadLen, parsed.payload.c_str(), parsed.distanceCm);
  
  // Parse start age from payload using common function
  int32_t startAge = parseStartAgeField(parsed.payload.c_str());
  if (startAge < 0 && parsed.payload != "-001") {
    DIAGE("UWB", "invalid age field '%s' (expected 4 digits or -001)", parsed.payload.c_str());
      return;
    }

  // Distance from module
  int32_t uwbDist = -1;
  if (parsed.hasDistance) {
    uwbDist = parsed.distanceCm;
  }

  DIAGD("UWB", "PARSED uwbDist=%ld cm, startAge=%ld ms (raw '%s')", 
       (long)uwbDist, (long)startAge, parsed.payload.c_str());

  // --- TagInfo update ---
  int tagIdx = -1;
  uint32_t nowMs = millis();

  // Find existing tag by address
  for (int i = 0; i < MAX_TAGS; i++) {
    if (tags[i].active && strcmp(tags[i].address, parsed.tagAddr.c_str()) == 0) {
      tagIdx = i;
      break;
    }
  }

  // If not found, register new tag in a free slot
  if (tagIdx == -1) {
    for (int i = 0; i < MAX_TAGS; i++) {
      if (!tags[i].active) {
        tagIdx = i;
        strncpy(tags[i].address, parsed.tagAddr.c_str(), sizeof(tags[i].address) - 1);
        tags[i].address[sizeof(tags[i].address) - 1] = '\0';
        tags[i].active = true;
        activeTagCount++;
        DIAGI("UWB", "New Tag registered: %s (slot %d)", tags[i].address, i);
        break;
      }
    }
  }

  if (tagIdx < 0) {
    DIAGW("UWB", "No free TagInfo slot, dropping packet");
    return;
  }

  // Save the most recent distance and timestamp for this tag
  tags[tagIdx].distance_cm = uwbDist;
  tags[tagIdx].lastRxTime = nowMs;

  // --- Handle new start event ---
  if (startAge >= 0 && startAge != tags[tagIdx].lastStartAge) {
    tags[tagIdx].lastStartAge = startAge;
    tagStartReceivedMs = nowMs - (uint32_t)startAge;
    tagStartPending = true;

    DIAGI("START", "");
    DIAGI("START", "========================================");
    DIAGI("START", "Received from Tag %s!", tags[tagIdx].address);
    DIAGI("START", "Start age: %ld ms", (long)startAge);
    DIAGI("START", "Start time: %lu ms", (unsigned long)tagStartReceivedMs);
    DIAGI("START", "========================================");
  }
}

/*
  Poll UWB module - parse incoming Tag data packets
  Uses shared line reader from UwbReyax module
*/
static void pollUWB() {
  // Use shared line reader
  if (uwbLineReader.poll()) {
    const String& line = uwbLineReader.getLine();
    DIAGD("UWB", "RAW %s", line.c_str());
    
    if (line.indexOf("+ANCHOR_RCV=") >= 0) {
      handleAnchorRcv(line);
  }
    
    uwbLineReader.clear();
  }
  
  // Tag expiry: remove tags that haven't been heard from in TAG_EXPIRE_MS
  #if (TAG_EXPIRE_MS > 0)
  {
    uint32_t nowMs = millis();
    for (int i = 0; i < MAX_TAGS; i++) {
      if (tags[i].active && tags[i].lastRxTime > 0) {
        uint32_t age = nowMs - tags[i].lastRxTime;
        if (age > TAG_EXPIRE_MS) {
          DIAGI("UWB", "Tag %s expired (no Rx for %lu ms)", tags[i].address, (unsigned long)age);
          tags[i].active = false;
          tags[i].distance_cm = -1;
          tags[i].lastStartAge = -1;
          tags[i].lastRxTime = 0;
          memset(tags[i].address, 0, sizeof(tags[i].address));
          if (activeTagCount > 0) activeTagCount--;
        }
      }
    }
  }
  #endif
}




// Periodically send a simple PING to the Tag so we can confirm
// ANCHOR → TAG traffic is working in the complex sketch.
static uint32_t lastTagPingMs = 0;

static void uwbPingTag(uint32_t now) {
  // Only ping every 1000 ms
  const uint32_t PING_INTERVAL_MS = 1000;

  if (now - lastTagPingMs < PING_INTERVAL_MS) {
    return;
  }
  lastTagPingMs = now;

  // Plain-English: This sends a tiny message ("PING") to one Tag address.
  // It is a connectivity check, not timing data.
  // Payload: "PING" (4 ASCII bytes, so length = 4)
  String cmd = "AT+ANCHOR_SEND=";
  cmd += DEBUG_TAG_ADDRESS;  // "TAG00001"
  cmd += ",4,PING";

  // Use common UWB send function
  uwbSendAT(UWB, cmd, 800, true);
}

// ================================================================================
// UWB Command Sending (Anchor → Tag)
// ================================================================================

// Send UWB command to all active tags
static void uwbSendCommandToTags(UwbCommand cmd, uint32_t param = 0) {
  char cmdPayload[20];
  size_t len = formatUwbCommand(cmd, param, cmdPayload, sizeof(cmdPayload));
  if (len == 0) return;
  
  // Send to all active tags
  for (int i = 0; i < MAX_TAGS; i++) {
    if (tags[i].active) {
      String atCmd = "AT+ANCHOR_SEND=";
      atCmd += tags[i].address;
      atCmd += ",";
      atCmd += String(len);
      atCmd += ",";
      atCmd += cmdPayload;
      
      uwbSendAT(UWB, atCmd, 500, false);  // Don't wait for OK (best-effort)
    }
  }
}

// Send command with retry (for critical transitions)
static void uwbSendCommandToTagsWithRetry(UwbCommand cmd, uint32_t param, int retries) {
  for (int i = 0; i < retries; i++) {
    uwbSendCommandToTags(cmd, param);
    if (i < retries - 1) delay(50);  // Small delay between retries
  }
}


// ================================================================================
// OTA FUNCTIONS
// ================================================================================
// Plain-English: OTA mode turns on WiFi and starts the ArduinoOTA handler so
// you can upload new firmware wirelessly.

static void startWiFiForOTA() {
  OtaConfig config = {};
  config.hostname = OTA_HOSTNAME;
  config.password = OTA_PASSWORD;
  config.wifiSsid = WIFI_SSID;
  config.wifiPass = WIFI_PASS;
  config.enableApFallback = true;  // Anchor: STA+AP fallback
  config.apSsidPrefix = "AnchorBeacon-";
  config.apPassword = "BeaconSetup";
  config.stopBleCallback = nullptr;  // Anchor doesn't stop BLE
  
  if (otaStart(config)) {
    gOTA = true;
    DIAGI("OTA", "OTA started");
  } else {
    DIAGE("OTA", "OTA start failed");
  }
}

#if (DEBUG_MODE == 2)
static void startWebDebug() {
  if (g_webDbgStarted) return;

  // Try STA first (from secrets.h)
  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  // Give STA a short chance to connect
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - t0) < 3500) {
    delay(50);
  }

  // Fallback to AP if STA fails
  if (WiFi.status() != WL_CONNECTED) {
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char apSsid[40];
    snprintf(apSsid, sizeof(apSsid), "anchor-debug-%02X%02X%02X", mac[3], mac[4], mac[5]);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(apSsid, "debugdebug");
    DIAGI("WEBDBG", "AP mode: %s", apSsid);
  }

  // mDNS
  const char* mdnsName = "anchor-beacon-debug";
  if (MDNS.begin(mdnsName)) {
    MDNS.addService("http", "tcp", 80);
  }

  // Start web + logger
  sbLogBegin(dbgServer, "Anchor_Beacon", 81, 32*1024);
  dbgServer.begin();
  sbLogEnableSerial(false);
  sbLogSetMinLevel(SBLogLevel::Debug);

  g_webDbgStarted = true;

  // Report connection info
  IPAddress apIP = WiFi.softAPIP();
  if (apIP[0] != 0) {
    DIAGI("WEBDBG", "AP IP: %s -> http://%s/log", apIP.toString().c_str(), apIP.toString().c_str());
  }

  if (WiFi.status() == WL_CONNECTED) {
    IPAddress staIP = WiFi.localIP();
    DIAGI("WEBDBG", "STA IP: %s -> http://%s/log", staIP.toString().c_str(), staIP.toString().c_str());
    DIAGI("WEBDBG", "mDNS: http://%s.local/log", mdnsName);
  } else {
    DIAGI("WEBDBG", "STA not connected (yet). AP direct-connect still works.");
  }
}
#endif

// ================================================================================
// PHASE CONTROL
// ================================================================================
// Plain-English: helper functions to change phases cleanly.

void enterPhase(Phase p) {
  phase = p;
  tPhaseStart = millis();
}

// Plain-English: when the app arms the device in AUTO mode, we choose a random delay
// (2–5 seconds). When that delay ends, the sprint begins automatically.
void armWithRandomCountdown() {
  enterPhase(Phase::ARMED);

  uint32_t seed = esp_timer_get_time() ^ millis() ^ (uint32_t)ESP.getEfuseMac();
  random16_add_entropy(seed & 0xFFFF);
  uint32_t dur = random(COUNTDOWN_MIN_MS, COUNTDOWN_MAX_MS + 1);
  countdownTargetMs = millis() + dur;

  DIAGI("ARM", "Countdown: %lu ms", (unsigned long)dur);
  
  // Send ARM_COUNTDOWN command to all tags
  uwbSendCommandToTags(UwbCommand::ARM_COUNTDOWN, dur);
}

// ================================================================================
// SERIAL INITIALIZATION
// ================================================================================

static void initSerial() {
#if (DEBUG_MODE == 1)
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 1500) delay(10);
  DIAGI("BOOT", "Serial ready");
#endif
}

// ================================================================================
// SETUP
// ================================================================================
// Plain-English: setup() runs once at power-on/reset. It initializes everything.

void setup() {
  // Initialize Serial (only when DEBUG_MODE == 1)
  initSerial();

#if (DEBUG_MODE == 2)
  startWebDebug();
#endif

  DIAGI("BOOT", "");
  DIAGI("BOOT", "================================================================================");
  DIAGI("BOOT", "Sprint Timer - ANCHOR BEACON v2.0 (UWB Communication)");
  DIAGI("BOOT", "================================================================================");
  DIAGI("BOOT", "");

  // FastLED (always initialize, needed for all states)
  FastLED.addLeds<WS2812B, PIN_LEDS, GRB>(leds, NUM_LEDS);
  FastLED.setDither(false);
  FastLED.setBrightness(200);
  FastLED.clear(true);
  FastLED.show();

  // Quick visual sign of life on boot.
  showStatusPixel(CRGB(0, 60, 180));  // dim blue dot appears almost instantly

  // GPIO: configure button input
  pinMode(PIN_BTN, INPUT_PULLUP);

  // Plain-English: RTC GPIO setup allows the pin to be used as a wake source in deep sleep
  // in other designs. In this sketch, it's mainly ensuring a pull-up is enabled.
  rtc_gpio_init((gpio_num_t)PIN_BTN);
  rtc_gpio_set_direction((gpio_num_t)PIN_BTN, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pulldown_dis((gpio_num_t)PIN_BTN);
  rtc_gpio_pullup_en((gpio_num_t)PIN_BTN);

#if 1  // UWB address / network config
  if (DEBUG_FIXED_UWB) {
    // Use hard-coded address/network for development.
    strncpy(MY_UWB_ADDRESS, DEBUG_ANCHOR_ADDRESS, sizeof(MY_UWB_ADDRESS) - 1);
    strncpy(MY_UWB_NETWORK, DEBUG_NETWORK_ID, sizeof(MY_UWB_NETWORK) - 1);
    MY_UWB_ADDRESS[sizeof(MY_UWB_ADDRESS) - 1] = '\0';
    MY_UWB_NETWORK[sizeof(MY_UWB_NETWORK) - 1] = '\0';

    DIAGI("DEBUG", "Using FIXED UWB config");
  } else {
    // Normal: derive address from MAC (unique per device)
    uint8_t mac[6];
    WiFi.macAddress(mac);
    snprintf(MY_UWB_ADDRESS, sizeof(MY_UWB_ADDRESS),
             "ANCH%02X%02X%02X", mac[3], mac[4], mac[5]);
  }
#endif

  DIAGI("UWB", "My Address: %s", MY_UWB_ADDRESS);
  DIAGI("UWB", "Network ID: %s", MY_UWB_NETWORK);

  // Initialize Tags array (clear all slots)
  for (int i = 0; i < MAX_TAGS; i++) {
    tags[i].active = false;
    tags[i].distance_cm = -1;
    tags[i].lastStartAge = -1;
    tags[i].lastRxTime = 0;
    memset(tags[i].address, 0, sizeof(tags[i].address));
  }

  // Determine boot mode based on button press duration
  bool bootOTA = false;
  bool goToSleep = false; // NOTE: declared but not used in current code

  uint32_t btnPressStart = millis();

  if (digitalRead(PIN_BTN) == LOW) {
    // Button is pressed - wait to see how long
    while (digitalRead(PIN_BTN) == LOW && (millis() - btnPressStart) < 5500) {
      delay(10);
    }
    uint32_t pressDuration = millis() - btnPressStart;

    if (pressDuration >= 5000) {
      // Long press (≥5s) - OTA mode
      bootOTA = true;
      DIAGI("BOOT", "Button ≥5s -> OTA mode");
    }
  }

  // Enter OTA mode if requested
  if (bootOTA) {
    powerState = PowerState::OTA_MODE;

    // Initialize peripherals for OTA
    DIAGI("OTA", "Initializing...");
    startWiFiForOTA();

    // Don't initialize BLE or UWB in OTA mode
    DIAGI("BOOT", "OTA mode active");
    return;
  }

  delay(50);

  // Initialize peripherals (TOF, UWB, BLE)
  // I2C + TOF
  Wire.begin(I2C_SDA, I2C_SCL);
  DIAGI("TOF", "Initializing VL53L1X...");

  if (tof.begin() != 0) {
    DIAGE("TOF", "Not detected");
    showStatusPixel(CRGB::Red);
    delay(1000);
  } else {
    tof.startRanging();
    tof.setDistanceModeShort();
    tof.setTimingBudgetInMs(20);
    DIAGI("TOF", "Ready");
  }

  // UWB serial port
  UWB.begin(UWB_BAUD, SERIAL_8N1, UWB_RX, UWB_TX);

  if (!uwbSync(UWB)) {
    DIAGE("UWB", "No response - continuing anyway");
  } else {
    initUWB();
  }

  // BLE
  startBLE();

  // Boot complete indicator
  FastLED.clear();
  showStatusPixel(CRGB::White);
  delay(100);

  enterPhase(Phase::STANDBY);

  DIAGI("BOOT", "Setup complete. PowerState: %d", (int)powerState);
}

// ================================================================================
// LOOP
// ================================================================================
// Plain-English: loop() runs over and over forever. It updates sensors,
// handles radio messages, and runs the "phase machine."

void loop() {
  const uint32_t now = millis();

#if (DEBUG_MODE == 2)
  dbgServer.handleClient();
  sbLogLoop();
#endif

  // ========================================================================
  // OTA MODE
  // ========================================================================
  if (powerState == PowerState::OTA_MODE) {
    // In OTA mode, we spend most of our time running the OTA handler.
    otaHandle();
    ledsOTAPulse(now);
    FastLED.show();
#if (DEBUG_MODE == 2)
    dbgServer.handleClient();
    sbLogLoop();
#endif
    delay(10);
    return;
  }

  // ========================================================================
  // AWAKE MODES - Normal Operation
  // ========================================================================

  // Button handling in awake mode
  // Plain-English: holding the button for ≥5 seconds switches into OTA mode.
  static uint32_t btnPressStart = 0;
  static bool btnWasPressed = false;
  bool btnPressed = (digitalRead(PIN_BTN) == LOW);

  if (btnPressed && !btnWasPressed) {
    btnPressStart = now;
  } else if (btnPressed && btnWasPressed) {
    // Check for long press (OTA)
    if (now - btnPressStart >= 5000) {
      DIAGI("BTN", "≥5s -> OTA");
      powerState = PowerState::OTA_MODE;
      startWiFiForOTA();
      return;
    }
  }
  btnWasPressed = btnPressed;

  // TOF reading
  // Plain-English: read the distance sensor if new data is ready.
  if (tof.checkForDataReady()) {
    int dist_mm = tof.getDistance();
    tof.clearInterrupt();
    tof_cm = (int32_t)(dist_mm / 10);
  }

  // UWB polling (receive Tag data)
  pollUWB();

  // UWB: periodically send a simple PING to the Tag (connectivity check)
  uwbPingTag(now);

  // Handle BLE arm command (AUTO mode only)
  if (armRequested && startMode == StartMode::AUTO_START) {
    armRequested = false;
    if (phase == Phase::STANDBY || phase == Phase::FINISHED) {
      DIAGI("ARM", "App countdown started (AUTO mode)");
      armWithRandomCountdown();
    }
  }

  // ========================================================================
  // PHASE MACHINE
  // ========================================================================
  // Plain-English: this switch decides what we do based on the current phase.

  switch (phase) {
    case Phase::STANDBY:
      // Idle animation
      ledsStandby(now);
      powerState = PowerState::AWAKE_STANDBY;

      // Check for Tag start (TAG_START mode only)
      // Plain-English: if the Tag tells us a start happened, we begin RUNNING.
      if (tagStartPending) {
        if (startMode == StartMode::TAG_START) {
          tagStartPending = false;
          runStartMs = tagStartReceivedMs;

          // Initialize finish detection
          belowConsec = 0;
          aboveConsec = ABOVE_CONSEC_REQUIRED;
          nearArmed = true;
          runIgnoreUntilMs = now + 300; // brief ignore window after start

          // Baseline is the "normal distance to background"
          baseline_cm = BASELINE_MAX_CM;
          if (tof_cm > 0) {
            uint16_t cm = (uint16_t)tof_cm;
            baseline_cm = (cm > BASELINE_MAX_CM) ? BASELINE_MAX_CM : cm;
          }

          DIAGI("RUN", "Started from Tag (TAG_START mode)");
          enterPhase(Phase::RUNNING);
          powerState = PowerState::AWAKE_RUNNING;
        } else {
          // In AUTO mode, ignore Tag start
          DIAGI("RUN", "Ignoring Tag start (AUTO mode)");
          tagStartPending = false;
        }
      }
      break;

    case Phase::ARMED:
      // Visual "armed" animation
      ledsFire(now);
      powerState = PowerState::AWAKE_STANDBY;

      // Resend COUNTDOWN command periodically during countdown (best-effort reliability)
      static uint32_t lastCountdownSend = 0;
      if (now - lastCountdownSend >= 250) {  // Every 250ms
        uint32_t remaining = (countdownTargetMs > now) ? (countdownTargetMs - now) : 0;
        if (remaining > 0) {
          uwbSendCommandToTags(UwbCommand::ARM_COUNTDOWN, remaining);
          lastCountdownSend = now;
        }
      }

      // Plain-English: when the random delay time is reached, move forward.
      if ((int32_t)(now - countdownTargetMs) >= 0) {
        enterPhase(Phase::COUNTDOWN);
        lastCountdownSend = 0;  // Reset for COUNTDOWN phase
      }
      break;

    case Phase::COUNTDOWN:
      // NOTE (code wins): COUNTDOWN uses the same countdownTargetMs as ARMED,
      // so in practice this phase may be very short or immediate.
      ledsFire(now);
      powerState = PowerState::AWAKE_STANDBY;
      if ((int32_t)(now - countdownTargetMs) >= 0) {
        // Start time is "now" in AUTO mode.
        runStartMs = now;

        // Initialize finish detection
        belowConsec = 0;
        aboveConsec = ABOVE_CONSEC_REQUIRED;
        nearArmed = true;
        runIgnoreUntilMs = now + 300;

        baseline_cm = BASELINE_MAX_CM;
        if (tof_cm > 0) {
          uint16_t cm = (uint16_t)tof_cm;
          baseline_cm = (cm > BASELINE_MAX_CM) ? BASELINE_MAX_CM : cm;
        }

        DIAGI("RUN", "Started from countdown");
        
        // Send GO command to all tags (with retry for reliability)
        uwbSendCommandToTagsWithRetry(UwbCommand::GO, 0, 3);
        
        enterPhase(Phase::RUNNING);
        powerState = PowerState::AWAKE_RUNNING;
      }
      break;

    case Phase::RUNNING:
      {
        // Running animation
        ledsGreenWaves(now);
        powerState = PowerState::AWAKE_RUNNING;

        // Finish detection
        // Plain-English: If the TOF distance suddenly drops by at least MIN_DROP_CM,
        // for at least BELOW_CONSEC_REQUIRED readings, we call it a finish.
        if (tof_cm > 0 && (int32_t)(now - runIgnoreUntilMs) >= 0) {
          uint16_t cur_cm = (uint16_t)tof_cm;
          if (cur_cm > BASELINE_MAX_CM) cur_cm = BASELINE_MAX_CM;

          const uint16_t drop_cm = (baseline_cm > cur_cm) ? (baseline_cm - cur_cm) : 0;

          if (cur_cm >= MIN_ABS_CM && drop_cm >= MIN_DROP_CM) {
            if (nearArmed) {
              belowConsec++;

              if (belowConsec >= BELOW_CONSEC_REQUIRED) {
                // FINISH!
                sprintMs = now - runStartMs;

                DIAGI("FINISH", "");
                DIAGI("FINISH", "========================================");
                DIAGI("FINISH", "Sprint time: %lu ms (%.3f s)", (unsigned long)sprintMs, sprintMs / 1000.0);
                DIAGI("FINISH", "Drop: %u cm", drop_cm);
                DIAGI("FINISH", "========================================");

                // Notify app
                if (chSprint) {
                  bleSetValueUint32(chSprint, sprintMs);
                  bleNotifyIfConnected(chSprint, bleClientConnected);
                }

                if (chStatus) {
                  char js[192];
                  snprintf(js, sizeof(js),
                           "{\"finish\":true,\"sprint_ms\":%lu,\"phase\":%u,\"t_ms\":%lu}",
                           (unsigned long)sprintMs, (unsigned)Phase::FINISHED, (unsigned long)now);
                  bleSetValueString(chStatus, js);
                  bleNotifyIfConnected(chStatus, bleClientConnected);
                }

                enterPhase(Phase::FINISHED);
                powerState = PowerState::AWAKE_STANDBY;
              }
            }
          } else {
            // Plain-English: if the reading goes back to normal, decay the counter.
            if (belowConsec > 0) belowConsec--;
          }
        }

        // Check for Tag start while running (shouldn't happen normally)
        if (tagStartPending) {
          DIAGW("RUN", "Tag start received while already running - ignoring");
          tagStartPending = false;
        }
        break;
      }

    case Phase::FINISHED:
      // After finishing, show rainbow for 5 seconds then return to standby.
      ledsRainbow(now);
      powerState = PowerState::AWAKE_STANDBY;
      if (now - tPhaseStart >= 5000) {
        // Send RESET command to all tags before returning to standby
        uwbSendCommandToTagsWithRetry(UwbCommand::RESET, 0, 3);
        enterPhase(Phase::STANDBY);
      }
      break;
  }

  // ========================================================================
  // BLE STATUS UPDATES
  // ========================================================================
  // Plain-English: Every ~300ms, send a "status report" to the phone app.
  static uint32_t lastBle = 0;
  if (now - lastBle >= 300) {
    lastBle = now;

    const bool have_start = (phase == Phase::RUNNING);
    const bool finished_now = (phase == Phase::FINISHED);

    // First active tag (for backward compatibility fields)
    int32_t tagDist = -1;
    uint8_t firstTagBatt = 0; // NOTE: battery is not actually populated in this sketch
    for (int i = 0; i < MAX_TAGS; i++) {
      if (tags[i].active && tags[i].distance_cm >= 0) {
        tagDist = tags[i].distance_cm;
        break;
      }
    }

    // The phone expects a 16-bit distance:
    // 0xFFFF means "unknown / not available".
    uint16_t distForBLE = (tagDist >= 0 && tagDist < 65535) ? (uint16_t)tagDist : 0xFFFF;

    // Build JSON status string
    char js[384];
    int len = snprintf(js, sizeof(js),
                       "{\"phase\":%u,\"power_state\":%u,"
                       "\"have_start\":%s,\"finish\":%s,"
                       "\"tof_cm\":%ld,\"uwb_cm\":%ld,\"lidar_cm\":%u,"
                       "\"uptime\":%lu,\"sprint_ms\":%lu,"
                       "\"start_mode\":%u,\"tags\":[",
                       (unsigned)phase,
                       (unsigned)powerState,
                       have_start ? "true" : "false",
                       finished_now ? "true" : "false",
                       (long)tof_cm,
                       (long)tagDist,
                       (unsigned)distForBLE,
                       (unsigned long)now,
                       (unsigned long)sprintMs,
                       (unsigned)startMode);

    // Add each known tag (address + last known distance)
    bool first = true;
    for (int i = 0; i < MAX_TAGS; i++) {
      if (!tags[i].active) continue;

      int n = snprintf(js + len, sizeof(js) - len,
                       "%s{\"addr\":\"%s\",\"uwb_cm\":%ld}",
                       first ? "" : ",",
                       tags[i].address,
                       (long)tags[i].distance_cm);
      if (n <= 0 || (size_t)n >= sizeof(js) - len) break;
      len += n;
      first = false;
    }

    snprintf(js + len, sizeof(js) - len, "]}");

    if (chStatus) {
      bleSetValueString(chStatus, js);
      bleNotifyIfConnected(chStatus, bleClientConnected);
    }

    // RANGE characteristic still just exposes primary distance
    if (chRange) {
      bleSetValueUint16(chRange, distForBLE);
      bleNotifyIfConnected(chRange, bleClientConnected);
    }
  }


  // ========================================================================
  // DEBUG OUTPUT
  // ========================================================================
  // Plain-English: print debugging info regularly to the Serial monitor.
  static uint32_t lastDbg = 0;
  if (now - lastDbg >= 1000) {
    lastDbg = now;

    // First active tag summary
    int32_t firstTagDist = -1;
    char firstTagAddr[16] = "";
    int32_t firstTagStartAge = -1;

    for (int i = 0; i < MAX_TAGS; i++) {
      if (!tags[i].active) continue;

      if (firstTagAddr[0] == '\0') {
        strncpy(firstTagAddr, tags[i].address, sizeof(firstTagAddr) - 1);
        firstTagAddr[sizeof(firstTagAddr) - 1] = '\0';
        firstTagDist = tags[i].distance_cm;
        firstTagStartAge = tags[i].lastStartAge;
      }
    }

    DIAGD("DBG", "t=%lu pwr=%d phase=%u tof=%ld armed=%d below=%u above=%u tags=%d uwb_first_cm=%ld tag=%s tag_startAge=%ld tagStartPending=%d tagStartReceivedMs=%lu",
      (unsigned long)now,
      (int)powerState,
      (unsigned)phase,
      (long)tof_cm,
      (int)nearArmed,
      (unsigned)belowConsec,
      (unsigned)aboveConsec,
      activeTagCount,
      (long)firstTagDist,
      (firstTagAddr[0] ? firstTagAddr : "-"),
      (long)firstTagStartAge,
      (int)tagStartPending,
      (unsigned long)tagStartReceivedMs);

    // Optional: per-tag detailed dump at lower rate
    static uint32_t lastTagDump = 0;
    if (now - lastTagDump >= 1000) {
      lastTagDump = now;
      for (int i = 0; i < MAX_TAGS; i++) {
        if (!tags[i].active) continue;
        DIAGD("TAG", "[%d] addr=%s active=%d dist_cm=%ld lastStartAge=%ld lastRx=%lu",
          i,
          tags[i].address,
          (int)tags[i].active,
          (long)tags[i].distance_cm,
          (long)tags[i].lastStartAge,
          (unsigned long)tags[i].lastRxTime);
      }
    }
  }

  // Push LED updates to the physical LED strip/matrix.
  FastLED.show();

  // Small delay to avoid maxing CPU; keeps things smooth.
  delay(2);
}

/*
  ================================================================================
  END OF ANCHOR BEACON FIRMWARE (UWB Communication)
  ================================================================================
  
  COMMUNICATION ARCHITECTURE:
  - BLE: Mobile app connection for control and data retrieval
  - UWB: ALL timing data with Tag beacons
  - NO ESP-NOW (completely removed)
  
  UWB DATA RECEPTION (CORRECTED TO MATCH CODE — code wins):
  The REYAX module reports received data as a text line:
    +ANCHOR_RCV=<tagAddr>,<len>,<data>,<distance>
  In this firmware:
  - <data> is expected to be 4 ASCII characters:
      "-001" = no start
      "0000".."9999" = start age (ms)
  - Distance is taken from the separate <distance> field in the +ANCHOR_RCV line,
    not from the payload.
  - Battery percentage is NOT parsed/stored by this code yet.
  
  OPERATION MODES:
  Mode 1 (App / AUTO_START): App sends arm command → random 2-5s delay → start timing
  Mode 2 (TAG_START): Tag detects runner → sends start age via UWB → Anchor begins timing
  
  Both modes use the same finish detection on the Anchor's TOF sensor.
  
  ================================================================================
*/
