/*
  ================================================================================
  Sprint Timer - WEARABLE TAG (Optional High-Frequency Split Device)
  ESP32-S3 Waveshare 1.69" LCD Dev Board
  ================================================================================
  GOALS FOR THIS REWRITE
  - Stop “freezes after a while”  -> I2C timeout + bus recovery + interrupt-gated touch reads
  - Stop “touch too touchy / double-acts” -> edge-trigger tap + require release + post-screen ignore window
  - Stop heat -> cooperative loop pacing + rate limiting + STA-first WiFi for SBLog + lower CPU optional
  - Remove heap churn in hot paths -> NO String building in split TX (fixed char buffers)
  - Keep Waveshare’s known-good init order -> Wire.begin -> CST816T begin -> gfx begin -> backlight

  IMPORTANT WAVESHARE DIFFERENCES INCORPORATED
  - They do: Wire.begin(...) BEFORE CST816T->begin()
  - They do: CST816T interrupt periodic mode
  - They do: gfx->begin(); THEN enable backlight; THEN clear screen
  - We do: ONLY read touch when interrupt flag set (prevents I2C starvation)

  NOTES
  - pin_config.h is assumed to define LCD_* pins, LCD_WIDTH/HEIGHT, IIC_SDA/IIC_SCL, TP_RST/TP_INT.
  - Do NOT re-#define those pins here; conflicts = weird behavior.
  - UWB_RX/UWB_TX are NOT provided by pin_config.h, so we define safe defaults if missing.
*/

// =================== Configuration Switches ===================
#define DIAG_VISUAL_ONLY 0  // 1 = Display-only error reporting (no Serial needed)
#define DEBUG_MODE 2        // 1 = Serial/USB CDC, 2 = SBLog web logger

// =================== Includes ===================
#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <Wire.h>
#include <SPI.h>
#include <math.h>
#include <secrets.h>

// Waveshare example uses HWCDC for USBSerial on S3
#include "HWCDC.h"
HWCDC USBSerial;

// Your repo common modules
#include <OtaSupport.h>
#include <UwbReyax.h>
#include <SBLog.h>
#include <Diag.h>

// Web debug logger (only compiled when DEBUG_MODE == 2)
#if (DEBUG_MODE == 2) && !DIAG_VISUAL_ONLY
  #include <ESPmDNS.h>
  #include <WebServer.h>
  #include <WebSocketsServer.h>
  #include <SBLog.h>
  #include <SBLogPage.h>
  static WebServer dbgServer(80);
  static bool g_webDbgStarted = false;
#endif

// Waveshare display/touch libs
#include "Arduino_GFX_Library.h"
#include "Arduino_DriveBus_Library.h"
#include "pin_config.h"

// =================== UWB UART Pins (defaults if not defined elsewhere) ===================
#ifndef UWB_RX
  #define UWB_RX 17
#endif
#ifndef UWB_TX
  #define UWB_TX 18
#endif
static const int UWB_BAUD = 115200;

// =================== Waveshare Display Objects ===================
Arduino_DataBus *bus = new Arduino_ESP32SPI(LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI);
Arduino_GFX *gfx = new Arduino_ST7789(
  bus,
  LCD_RST /* RST */,
  0 /* rotation */,
  true /* IPS */,
  LCD_WIDTH,
  LCD_HEIGHT,
  0, 20, 0, 0
);

// =================== Touch (CST816T) ===================
#define CST816T_DEVICE_ADDRESS 0x15

std::shared_ptr<Arduino_IIC_DriveBus> IIC_Bus =
  std::make_shared<Arduino_HWIIC>(IIC_SDA, IIC_SCL, &Wire);

void Arduino_IIC_Touch_Interrupt(void);
std::unique_ptr<Arduino_IIC> CST816T(
  new Arduino_CST816x(IIC_Bus, CST816T_DEVICE_ADDRESS, TP_RST, TP_INT, Arduino_IIC_Touch_Interrupt)
);

// Touch IRQ tripwire
static volatile uint32_t g_lastTouchIrqMs = 0;

void Arduino_IIC_Touch_Interrupt(void) {
  CST816T->IIC_Interrupt_Flag = true;
  g_lastTouchIrqMs = millis();
}

// =================== Backlight PWM (Waveshare has example code using LEDC) ===================
constexpr int BL_FREQ = 5000;     // 5 kHz
constexpr int BL_RES_BITS = 8;    // 0..255

static void initBacklight() {
  pinMode(LCD_BL, OUTPUT);
  // New LEDC API (ESP32 core 3.x): attach by PIN
  ledcAttach(LCD_BL, BL_FREQ, BL_RES_BITS);
  ledcWrite(LCD_BL, 255);
}

static void setBacklight(uint8_t level) {
  ledcWrite(LCD_BL, level);
}

// =================== Power / OTA ===================
enum class PowerState : uint8_t { AWAKE_STANDBY, OTA_MODE };
static PowerState powerState = PowerState::AWAKE_STANDBY;

#define PIN_OTA_BTN 0 // Boot button

// =================== UWB Config (debug fixed) ===================
static const bool DEBUG_FIXED_UWB = true;
static const char DEBUG_UWB_NETWORK[] = "REYAX123";
static const char DEBUG_WEARABLE_ADDRESS[] = "WEAR0001";
static const char DEBUG_ANCHOR_ADDRESS[] = "ANCH0001";

static HardwareSerial UWB(1);
static UwbLineReader uwbLineReader(UWB, 256);

static bool isPaired = false;
static char MY_UWB_ADDRESS[16] = "";
static char ANCHOR_UWB_NETWORK[32] = "";
static char ANCHOR_UWB_ADDRESS[16] = "";

// =================== Run State ===================
enum class RunState : uint8_t { DISARMED, ARMED_COUNTDOWN, ARMED_RUNNING, WAIT_RESET };
static RunState runState = RunState::DISARMED;
static uint32_t countdownEndMs = 0;
static uint32_t runStartMs = 0;

// =================== UI ===================
#define MAX_USER_NAMES 10
static const char* USER_NAMES[MAX_USER_NAMES] = {
  "Runner 1","Runner 2","Runner 3","Runner 4","Runner 5",
  "Runner 6","Runner 7","Runner 8","Runner 9","Runner 10"
};
static uint8_t selectedUserId = 0;

enum class UiScreen : uint8_t { HOME, USER_SELECT, ARM, RUNNING, RESULTS };
static UiScreen currentScreen = UiScreen::HOME;
static UiScreen lastDrawnScreen = (UiScreen)99;
static bool displayInitialized = false;
static bool touchInitialized = false;

// =================== High-frequency split ===================
static const uint32_t SPLIT_INTERVAL_MS = 50; // 20Hz default
static uint32_t lastSplitSendMs = 0;
static uint32_t splitCounter = 0;

// =================== IMU (QMI8658) ===================
#define QMI8658_ADDR 0x6B
#define QMI8658_REG_WHO_AM_I 0x00
#define QMI8658_REG_CTRL1    0x02
#define QMI8658_REG_CTRL2    0x03
#define QMI8658_REG_ACCEL_X_L 0x35

static bool imuInitialized = false;
static uint32_t lastAccelReadMs = 0;
static const uint32_t ACCEL_READ_INTERVAL_MS = 5; // 200Hz target (rate-limited)
static float lastAccelMagnitude = 0.0f;
static float peakAccelMagnitude = 0.0f;
static uint32_t peakAccelTimeMs = 0;

// Optional accel ring buffer
struct AccelSample { float x,y,z; float magnitude; uint32_t timestamp; };
#define ACCEL_BUFFER_SIZE 2000
static AccelSample* accelBuffer = nullptr;
static uint16_t accelBufferHead = 0;
static uint16_t accelBufferCount = 0;

// =================== I2C Safety / Recovery ===================
static uint8_t g_i2cFailStreak = 0;

static void initI2CSafety() {
  Wire.setClock(400000);
  Wire.setTimeOut(20); // CRITICAL: prevent infinite blocking if bus wedges
}

static void i2cRecoverBus() {
  DIAGW("I2C", "Recover bus");

  // Toggle SCL to free stuck slave (SDA held low)
  pinMode(IIC_SCL, OUTPUT_OPEN_DRAIN);
  pinMode(IIC_SDA, OUTPUT_OPEN_DRAIN);
  digitalWrite(IIC_SDA, HIGH);
  digitalWrite(IIC_SCL, HIGH);
  delayMicroseconds(5);

  for (int i = 0; i < 18 && digitalRead(IIC_SDA) == LOW; i++) {
    digitalWrite(IIC_SCL, LOW);  delayMicroseconds(5);
    digitalWrite(IIC_SCL, HIGH); delayMicroseconds(5);
  }

  // STOP condition
  digitalWrite(IIC_SCL, HIGH); delayMicroseconds(5);
  digitalWrite(IIC_SDA, HIGH); delayMicroseconds(5);

  Wire.end();
  delay(2);
  Wire.begin(IIC_SDA, IIC_SCL);
  initI2CSafety();

  g_i2cFailStreak = 0;
}

static inline void i2cFailBump(const char* tag) {
  g_i2cFailStreak++;
  if (g_i2cFailStreak >= 6) {
    DIAGE(tag, "I2C fail streak -> recover");
    i2cRecoverBus();
  }
}
static inline void i2cOk() { g_i2cFailStreak = 0; }

// =================== Touch Event State Machine (fix “too touchy”) ===================
static uint16_t g_touchX = 0, g_touchY = 0;
static bool g_touchDown = false;
static bool g_touchDownPrev = false;
static uint32_t g_touchDownSince = 0;
static uint32_t g_ignoreTouchesUntil = 0;

static const uint32_t TOUCH_READ_INTERVAL_MS = 12;     // ~83Hz max (still gated by IRQ)
static const uint32_t TOUCH_DEBOUNCE_MS      = 35;     // stable press before firing
static const uint32_t TOUCH_POST_SCREEN_MS   = 250;    // ignore after screen transition

static bool readTouchRawRateLimited(uint32_t now, int32_t &x, int32_t &y) {
  static uint32_t lastRead = 0;

  // KEY FIX: don't poll touch unless interrupt flag set
  if (!CST816T->IIC_Interrupt_Flag) return false;

  // Still rate-limit to keep bus healthy if IRQ storms
  if (now - lastRead < TOUCH_READ_INTERVAL_MS) return false;
  lastRead = now;

  // Clear the flag before read (so a missed ISR doesn't wedge us)
  CST816T->IIC_Interrupt_Flag = false;

  x = CST816T->IIC_Read_Device_Value(CST816T->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_X);
  y = CST816T->IIC_Read_Device_Value(CST816T->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_Y);

  return true;
}

static void onScreenChanged(uint32_t now) {
  lastDrawnScreen = (UiScreen)99;
  g_ignoreTouchesUntil = now + TOUCH_POST_SCREEN_MS;
}

static void handleTap(uint32_t now, uint16_t tx, uint16_t ty);

static void processTouch(uint32_t now) {
  if (!touchInitialized) return;
  if (now < g_ignoreTouchesUntil) return;

  int32_t x = -1, y = -1;
  if (!readTouchRawRateLimited(now, x, y)) return;

  bool down = (x > 20 && y > 20 && x < (int32_t)LCD_WIDTH && y < (int32_t)LCD_HEIGHT);

  g_touchDownPrev = g_touchDown;
  g_touchDown = down;

  if (g_touchDown && !g_touchDownPrev) {
    g_touchDownSince = now;
  }

  if (!g_touchDown && g_touchDownPrev) {
    return; // release re-arms
  }

  static bool tapFiredForThisPress = false;

  if (g_touchDown && !g_touchDownPrev) {
    tapFiredForThisPress = false;
  }

  if (g_touchDown && !tapFiredForThisPress) {
    if ((now - g_touchDownSince) >= TOUCH_DEBOUNCE_MS) {
      tapFiredForThisPress = true;
      g_touchX = (uint16_t)x;
      g_touchY = (uint16_t)y;
      handleTap(now, g_touchX, g_touchY);
    }
  }
}

// =================== Display ===================
static void initDisplay() {
  DIAGI("LCD", "Init begin");
  gfx->begin();
  initBacklight();
  gfx->fillScreen(BLACK);
  displayInitialized = true;
  DIAGI("LCD", "Init OK");
}

static void drawHomeScreen() {
  gfx->fillScreen(BLACK);
  gfx->setTextColor(WHITE);
  gfx->setTextSize(2);
  gfx->setCursor(10, 10);
  gfx->print("Sprint Wearable");

  gfx->setTextSize(1);
  gfx->setCursor(10, 45);
  const char* st = "DISARMED";
  if (runState == RunState::ARMED_COUNTDOWN) st = "COUNTDOWN";
  else if (runState == RunState::ARMED_RUNNING) st = "RUNNING";
  else if (runState == RunState::WAIT_RESET) st = "WAIT RESET";
  gfx->printf("State: %s", st);

  gfx->setCursor(10, 65);
  gfx->printf("User: %s", USER_NAMES[selectedUserId]);

  gfx->setCursor(10, 85);
  gfx->printf("UWB: %s", isPaired ? "PAIRED" : "NOT PAIRED");

  gfx->setCursor(10, 220);
  gfx->print("Tap to select user");
}

static void drawUserSelectScreen() {
  gfx->fillScreen(BLACK);
  gfx->setTextColor(WHITE);
  gfx->setTextSize(2);
  gfx->setCursor(10, 10);
  gfx->print("Select User:");

  int y = 40;
  for (int i = 0; i < MAX_USER_NAMES && y < 240; i++) {
    if (i == selectedUserId) gfx->fillRect(5, y - 4, 230, 24, BLUE);
    gfx->setTextColor(WHITE);
    gfx->setTextSize(2);
    gfx->setCursor(10, y);
    gfx->print(USER_NAMES[i]);
    y += 28;
  }

  gfx->setTextSize(1);
  gfx->setCursor(10, 260);
  gfx->print("Tap a name");
}

static void drawArmScreen() {
  gfx->fillScreen(BLACK);
  gfx->setTextColor(WHITE);
  gfx->setTextSize(4);
  gfx->setCursor(10, 40);
  gfx->print("ARM");

  gfx->setTextSize(2);
  gfx->setCursor(10, 110);
  gfx->printf("User: %s", USER_NAMES[selectedUserId]);

  gfx->setTextSize(1);
  gfx->setCursor(10, 240);
  gfx->print("Tap to request ARM");
}

static void drawRunningScreenStatic() {
  gfx->fillScreen(BLACK);
  gfx->setTextColor(WHITE);
  gfx->setTextSize(2);
  gfx->setCursor(10, 10);
  gfx->print("RUNNING");
}

static void updateRunningDynamic() {
  if (!displayInitialized) return;
  if (currentScreen != UiScreen::RUNNING) return;

  gfx->fillRect(0, 50, LCD_WIDTH, 190, BLACK);

  if (runStartMs > 0) {
    uint32_t elapsed = millis() - runStartMs;
    uint32_t s  = elapsed / 1000;
    uint32_t cs = (elapsed % 1000) / 10;

    gfx->setTextColor(WHITE);
    gfx->setTextSize(4);
    gfx->setCursor(20, 70);
    gfx->printf("%lu.%02lu", (unsigned long)s, (unsigned long)cs);
  }

  gfx->setTextSize(2);
  gfx->setCursor(10, 150);
  gfx->printf("Splits: %lu", (unsigned long)splitCounter);

  gfx->setCursor(10, 180);
  gfx->printf("Accel: %.2fg", lastAccelMagnitude);
}

static void drawResultsScreen() {
  gfx->fillScreen(BLACK);
  gfx->setTextColor(WHITE);
  gfx->setTextSize(2);
  gfx->setCursor(10, 10);
  gfx->print("RESULTS");

  if (runStartMs > 0) {
    uint32_t elapsed = millis() - runStartMs;
    gfx->setTextSize(3);
    gfx->setCursor(10, 50);
    gfx->printf("%lu.%03lu s", (unsigned long)(elapsed / 1000), (unsigned long)(elapsed % 1000));
  }

  gfx->setTextSize(2);
  gfx->setCursor(10, 110);
  gfx->printf("Splits: %lu", (unsigned long)splitCounter);

  gfx->setCursor(10, 140);
  gfx->printf("Peak: %.2fg", peakAccelMagnitude);

  if (peakAccelTimeMs > 0) {
    gfx->setCursor(10, 170);
    gfx->printf("At: %lu ms", (unsigned long)peakAccelTimeMs);
  }
}

static void updateDisplayIfNeeded() {
  if (!displayInitialized) return;
  if (currentScreen == lastDrawnScreen) return;

  lastDrawnScreen = currentScreen;

  switch (currentScreen) {
    case UiScreen::HOME:        drawHomeScreen(); break;
    case UiScreen::USER_SELECT: drawUserSelectScreen(); break;
    case UiScreen::ARM:         drawArmScreen(); break;
    case UiScreen::RUNNING:     drawRunningScreenStatic(); break;
    case UiScreen::RESULTS:     drawResultsScreen(); break;
  }
}

// =================== IMU ===================
// =================== IMU (QMI8658) ===================
static bool initIMU() {
  // WHO_AM_I
  Wire.beginTransmission(QMI8658_ADDR);
  Wire.write(QMI8658_REG_WHO_AM_I);
  if (Wire.endTransmission() != 0) { i2cFailBump("IMU"); return false; }

  int got = Wire.requestFrom(QMI8658_ADDR, 1);
  if (got != 1) { i2cFailBump("IMU"); return false; }

  uint8_t whoami = Wire.read();
  if (whoami != 0x05) {
    DIAGE("IMU", "WHO_AM_I 0x%02X != 0x05", whoami);
    return false;
  }

  // CTRL1
  Wire.beginTransmission(QMI8658_ADDR);
  Wire.write(QMI8658_REG_CTRL1);
  Wire.write(0x60);
  if (Wire.endTransmission() != 0) { i2cFailBump("IMU"); return false; }

  // CTRL2
  Wire.beginTransmission(QMI8658_ADDR);
  Wire.write(QMI8658_REG_CTRL2);
  Wire.write(0x60);
  if (Wire.endTransmission() != 0) { i2cFailBump("IMU"); return false; }

  i2cOk();
  DIAGI("IMU", "Init OK");
  return true;
}

static bool readAccelerometer(float& x, float& y, float& z) {
  Wire.beginTransmission(QMI8658_ADDR);
  Wire.write(QMI8658_REG_ACCEL_X_L);
  if (Wire.endTransmission() != 0) return false;

  int got = Wire.requestFrom(QMI8658_ADDR, 6);
  if (got != 6) return false;

  int16_t ax = Wire.read() | (Wire.read() << 8);
  int16_t ay = Wire.read() | (Wire.read() << 8);
  int16_t az = Wire.read() | (Wire.read() << 8);

  x = (float)ax / 4096.0f;
  y = (float)ay / 4096.0f;
  z = (float)az / 4096.0f;
  return true;
}

static inline void pushAccelSample(float ax, float ay, float az, float mag, uint32_t t) {
  if (!accelBuffer) return;
  accelBuffer[accelBufferHead] = {ax, ay, az, mag, t};
  accelBufferHead = (accelBufferHead + 1) % ACCEL_BUFFER_SIZE;
  if (accelBufferCount < ACCEL_BUFFER_SIZE) accelBufferCount++;
}

static void sampleAcceleration(uint32_t now) {
  if (!imuInitialized) return;
  if (runState != RunState::ARMED_RUNNING) return;
  if (now - lastAccelReadMs < ACCEL_READ_INTERVAL_MS) return;
  lastAccelReadMs = now;

  float ax, ay, az;
  if (!readAccelerometer(ax, ay, az)) {
    i2cFailBump("IMU");
    return;
  }
  i2cOk();

  float mag = sqrtf(ax*ax + ay*ay + az*az);
  lastAccelMagnitude = mag;

  if (mag > peakAccelMagnitude) {
    peakAccelMagnitude = mag;
    peakAccelTimeMs = (runStartMs > 0) ? (now - runStartMs) : 0;
  }

  pushAccelSample(ax, ay, az, mag, (runStartMs > 0) ? (now - runStartMs) : 0);
}


// =================== Web Debug (STA-first to reduce heat) ===================
#if (DEBUG_MODE == 2) && !DIAG_VISUAL_ONLY
static void startWebDebug() {
  if (g_webDbgStarted) return;

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - t0) < 3500) {
    delay(20);
    yield();
  }

  if (WiFi.status() != WL_CONNECTED) {
    WiFi.mode(WIFI_AP_STA);

    uint8_t mac[6];
    WiFi.macAddress(mac);
    char apSsid[40];
    snprintf(apSsid, sizeof(apSsid), "sprint-wearable-debug-%02X%02X%02X", mac[3], mac[4], mac[5]);

    WiFi.softAP(apSsid);
    DIAGI("WEBDBG", "STA fail -> AP: %s", apSsid);
    DIAGI("WEBDBG", "AP IP: %s", WiFi.softAPIP().toString().c_str());
  } else {
    DIAGI("WEBDBG", "STA IP: %s", WiFi.localIP().toString().c_str());
  }

  WiFi.setSleep(false); // KEY: keep websockets stable

  const char* mdnsName = "sprint-wearable-debug";
  if (MDNS.begin(mdnsName)) {
    MDNS.addService("http", "tcp", 80);
  }

  sbLogBegin(dbgServer, "sprint-wearable", 81, 100);
  dbgServer.begin();
  sbLogEnableSerial(false);
  sbLogSetMinLevel(SBLogLevel::Info);

  g_webDbgStarted = true;
  DIAGI("SBLOG", "Logger online: http://sprint-wearable-debug.local/log");
}
#endif

// =================== OTA ===================
static void startWiFiAndOTA() {
  OtaConfig config = {};
  config.hostname = "sprint-wearable";
  config.password = nullptr;
  config.wifiSsid = WIFI_SSID;
  config.wifiPass = WIFI_PASS;
  config.enableApFallback = true;
  config.apSsidPrefix = "sprint-wearable-debug-";
  config.apPassword = nullptr;

  if (otaStart(config)) {
    powerState = PowerState::OTA_MODE;
    DIAGI("OTA", "Started");
  } else {
    DIAGE("OTA", "Start failed");
  }
}

// =================== UWB TX (TRULY non-blocking) ===================
static inline void uwbSendRawBestEffort(const char* atCmd) {
  UWB.print(atCmd);
  UWB.print("\r\n");
}

// Non-blocking scheduled ARM (no delay())
static bool g_armPending = false;
static uint32_t g_armSendAt = 0;

static void sendUserIdentity() {
  if (!isPaired) return;

  char payload[4];
  snprintf(payload, sizeof(payload), "U%02u", selectedUserId);

  char cmd[32];
  snprintf(cmd, sizeof(cmd), "AT+TAG_SEND=%u,%s", (unsigned)strlen(payload), payload);

  uwbSendRawBestEffort(cmd);
}

static void requestArm() {
  if (!isPaired) return;

  sendUserIdentity();
  g_armPending = true;
  g_armSendAt = millis() + 60;
}

static void serviceArmPending(uint32_t now) {
  if (!g_armPending) return;
  if ((int32_t)(now - g_armSendAt) < 0) return;

  g_armPending = false;
  uwbSendRawBestEffort("AT+TAG_SEND=3,ARM");
  DIAGI("UWB", "ARM request sent");
}

static void sendSplitPacket(uint32_t now) {
  if (runState != RunState::ARMED_RUNNING) return;
  if (!isPaired) return;
  if (now - lastSplitSendMs < SPLIT_INTERVAL_MS) return;
  lastSplitSendMs = now;

  uint32_t splitAge = (runStartMs > 0) ? (now - runStartMs) : 0;
  if (splitAge > 9999) splitAge = 9999;

  uint8_t accelQ = (uint8_t)(lastAccelMagnitude * 10.0f);
  if (accelQ > 99) accelQ = 99;

  char payload[9];
  snprintf(payload, sizeof(payload), "S%04luA%02u", (unsigned long)splitAge, accelQ);

  char cmd[32];
  snprintf(cmd, sizeof(cmd), "AT+TAG_SEND=%u,%s", (unsigned)strlen(payload), payload);

  uwbSendRawBestEffort(cmd);
  splitCounter++;
}

// =================== UWB RX ===================
static void handleUwbCommand(UwbCommand cmd, uint32_t param, uint32_t now) {
  switch (cmd) {
    case UwbCommand::ARM_COUNTDOWN:
      if (runState == RunState::DISARMED || runState == RunState::WAIT_RESET) {
        runState = RunState::ARMED_COUNTDOWN;
        countdownEndMs = now + param;
        currentScreen = UiScreen::ARM;
        onScreenChanged(now);
      } else if (runState == RunState::ARMED_COUNTDOWN) {
        countdownEndMs = now + param;
      }
      break;

    case UwbCommand::GO:
      if (runState == RunState::ARMED_COUNTDOWN) {
        runState = RunState::ARMED_RUNNING;
        runStartMs = now;
        splitCounter = 0;
        peakAccelMagnitude = 0;
        peakAccelTimeMs = 0;
        currentScreen = UiScreen::RUNNING;
        onScreenChanged(now);
      }
      break;

    case UwbCommand::RESET:
      runState = RunState::DISARMED;
      countdownEndMs = 0;
      currentScreen = UiScreen::RESULTS;
      onScreenChanged(now);
      break;

    default:
      break;
  }
}

static void pollUWB() {
  if (!uwbLineReader.poll()) return;

  const String& line = uwbLineReader.getLine();

  if (line.indexOf("+TAG_RCV=") >= 0) {
    int idx = line.indexOf("+TAG_RCV=");
    int lenIdx = idx + 9;
    int commaIdx = line.indexOf(',', lenIdx);
    if (commaIdx > 0) {
      int payloadLen = line.substring(lenIdx, commaIdx).toInt();
      String payload = line.substring(commaIdx + 1);
      if (payloadLen > 0 && payload.length() >= payloadLen) {
        payload = payload.substring(0, payloadLen);

        UwbCommand cmd = UwbCommand::NONE;
        uint32_t param = 0;
        if (parseUwbCommand(payload, cmd, param)) {
          handleUwbCommand(cmd, param, millis());
        }
      }
    }
  }

  uwbLineReader.clear();
}

// =================== Touch Tap Handler ===================
static void handleTap(uint32_t now, uint16_t tx, uint16_t ty) {
  if (currentScreen == UiScreen::HOME) {
    currentScreen = UiScreen::USER_SELECT;
    onScreenChanged(now);
    return;
  }

  if (currentScreen == UiScreen::USER_SELECT) {
    if (ty >= 40 && ty <= 40 + (MAX_USER_NAMES * 28)) {
      int row = ((int)ty - 40) / 28;
      if (row >= 0 && row < MAX_USER_NAMES) {
        selectedUserId = (uint8_t)row;
        sendUserIdentity();
        currentScreen = UiScreen::ARM;
        onScreenChanged(now);
      }
    }
    return;
  }

  if (currentScreen == UiScreen::ARM) {
    if (runState == RunState::DISARMED) {
      requestArm();
    }
    return;
  }
}

// =================== Setup ===================
void setup() {
  setCpuFrequencyMhz(160);

  #if (DEBUG_MODE == 1)
    USBSerial.begin(115200);
  #endif

  #if (DEBUG_MODE == 2) && !DIAG_VISUAL_ONLY
    startWebDebug();
  #endif

  DIAGI("BOOT", "Wearable boot");

  pinMode(PIN_OTA_BTN, INPUT_PULLUP);

  if (psramFound()) accelBuffer = (AccelSample*)ps_malloc(ACCEL_BUFFER_SIZE * sizeof(AccelSample));
  else accelBuffer = (AccelSample*)malloc(ACCEL_BUFFER_SIZE * sizeof(AccelSample));
  DIAGI("MEM", "Accel buf: %s", accelBuffer ? "OK" : "FAIL");

  // ---- I2C init FIRST (match Waveshare) ----
  Wire.begin(IIC_SDA, IIC_SCL);
  initI2CSafety();

  // ---- Touch init ----
  bool touchOk = false;
  for (int attempt = 0; attempt < 6; attempt++) {
    if (CST816T->begin()) { touchOk = true; break; }
    delay(150);
    yield();
  }
  if (!touchOk) {
    DIAGE("TOUCH", "Init FAIL");
    touchInitialized = false;
  } else {
    touchInitialized = true;
    CST816T->IIC_Write_Device_State(
      CST816T->Arduino_IIC_Touch::Device::TOUCH_DEVICE_INTERRUPT_MODE,
      CST816T->Arduino_IIC_Touch::Device_Mode::TOUCH_DEVICE_INTERRUPT_PERIODIC
    );
    DIAGI("TOUCH", "Init OK");
  }

  // OTA-on-boot (hold button >=5s)
  bool bootOTA = false;
  if (digitalRead(PIN_OTA_BTN) == LOW) {
    uint32_t t0 = millis();
    while (digitalRead(PIN_OTA_BTN) == LOW && (millis() - t0) < 5500) {
      delay(10);
      yield();
    }
    if ((millis() - t0) >= 5000) bootOTA = true;
  }
  if (bootOTA) {
    DIAGI("BOOT", "OTA mode");
    startWiFiAndOTA();
    return;
  }

  // ---- Display init AFTER touch ----
  initDisplay();
  currentScreen = UiScreen::HOME;
  onScreenChanged(millis());
  updateDisplayIfNeeded();

  // ---- IMU init ----
  imuInitialized = initIMU();
  if (!imuInitialized) DIAGW("IMU", "Disabled");

  // ---- UWB init ----
  UWB.begin(UWB_BAUD, SERIAL_8N1, UWB_RX, UWB_TX);

  if (!uwbSync(UWB)) {
    DIAGE("UWB", "No response");
  } else {
    if (DEBUG_FIXED_UWB) {
      strncpy(MY_UWB_ADDRESS, DEBUG_WEARABLE_ADDRESS, sizeof(MY_UWB_ADDRESS) - 1);
      strncpy(ANCHOR_UWB_NETWORK, DEBUG_UWB_NETWORK, sizeof(ANCHOR_UWB_NETWORK) - 1);
      strncpy(ANCHOR_UWB_ADDRESS, DEBUG_ANCHOR_ADDRESS, sizeof(ANCHOR_UWB_ADDRESS) - 1);
      isPaired = true;

      if (!uwbConfigure(UWB, UwbRole::TAG, ANCHOR_UWB_NETWORK, MY_UWB_ADDRESS)) {
        DIAGE("UWB", "Configure FAIL");
      } else {
        DIAGI("UWB", "Configured");
      }
    } else {
      Preferences prefs;
      prefs.begin("sprint-wearable", true);
      isPaired = prefs.getBool("paired", false);
      if (isPaired) {
        String net = prefs.getString("uwb_network", "");
        String addr = prefs.getString("anchor_addr", "");
        strncpy(ANCHOR_UWB_NETWORK, net.c_str(), sizeof(ANCHOR_UWB_NETWORK) - 1);
        strncpy(ANCHOR_UWB_ADDRESS, addr.c_str(), sizeof(ANCHOR_UWB_ADDRESS) - 1);
        strncpy(MY_UWB_ADDRESS, prefs.getString("my_addr", "").c_str(), sizeof(MY_UWB_ADDRESS) - 1);
        uwbConfigure(UWB, UwbRole::TAG, ANCHOR_UWB_NETWORK, MY_UWB_ADDRESS);
      }
      prefs.end();
    }
  }

  DIAGI("BOOT", "Setup done");
}

// =================== Loop ===================
void loop() {
  uint32_t now = millis();

  // ALWAYS service web logger first (prevents starvation)
  #if (DEBUG_MODE == 2) && !DIAG_VISUAL_ONLY
    if (g_webDbgStarted) {
      dbgServer.handleClient();
      sbLogLoop();
    }
  #endif

  // Touch IRQ watchdog -> I2C recover if it "dies"
  if (touchInitialized) {
    uint32_t lastIrq = (uint32_t)g_lastTouchIrqMs;
    if (lastIrq != 0 && (now - lastIrq) > 2000) {
      DIAGW("TOUCH", "No IRQ 2s -> I2C recover");
      i2cRecoverBus();
      g_lastTouchIrqMs = now;
    }
  }

  // OTA mode
  if (powerState == PowerState::OTA_MODE) {
    otaHandle();
    delay(10);
    return;
  }

  // Long-press to OTA (non-blocking)
  static uint32_t btnPressStart = 0;
  static bool btnWasPressed = false;
  bool btnPressed = (digitalRead(PIN_OTA_BTN) == LOW);

  if (btnPressed && !btnWasPressed) btnPressStart = now;
  if (btnPressed && btnWasPressed && (now - btnPressStart >= 5000)) {
    DIAGI("BTN", "OTA");
    startWiFiAndOTA();
    return;
  }
  btnWasPressed = btnPressed;

  // Touch
  processTouch(now);

  // UWB RX
  pollUWB();

  // IMU (fixed)
  sampleAcceleration(now);

  // UWB TX scheduled ARM
  serviceArmPending(now);

  // Splits
  sendSplitPacket(now);

  // Display screen changes only
  updateDisplayIfNeeded();

  // Running dynamic region at sane rate
  static uint32_t lastRunDyn = 0;
  if (currentScreen == UiScreen::RUNNING && (now - lastRunDyn) >= 100) {
    lastRunDyn = now;
    updateRunningDynamic();
  }

  // Auto results -> home after 5s
  static uint32_t resultsShownAt = 0;
  if (currentScreen == UiScreen::RESULTS && resultsShownAt == 0) resultsShownAt = now;
  if (currentScreen != UiScreen::RESULTS) resultsShownAt = 0;
  if (currentScreen == UiScreen::RESULTS && resultsShownAt && (now - resultsShownAt) > 5000) {
    currentScreen = UiScreen::HOME;
    onScreenChanged(now);
  }

  delay(2);
  yield();
}
