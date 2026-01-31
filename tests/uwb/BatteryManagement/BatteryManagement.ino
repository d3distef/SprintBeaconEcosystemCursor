#include <FastLED.h>

// --------- Pins ---------
const int PIN_BATT_SENSE   = 7;   // ADC: battery voltage divider
const int PIN_3V_CTRL      = 5;   // 3.3V rail control (S8050 base via 10k)
const int PIN_CHARGE_SENSE = 4;   // charger 5V sense (via divider)

// I2C pins for TOF rail (so we can "disconnect" them when 3.3V is off)
#define I2C_SDA  10
#define I2C_SCL  11

// Onboard RGB LED (WS2812) on GPIO 21
#define LED_PIN 21
#define NUM_LEDS 1
CRGB leds[NUM_LEDS];

// --------- Battery / ADC config ---------
const float ADC_REF_V        = 3.3f;
const int   ADC_MAX          = 4095;

// You said you used 100k / 100k -> 2:1 divider
const float BATT_DIVIDER_RATIO = 2.0f;
const float BATT_CAL           = 1.08f;  // from 3.945 / 3.668 ≈ 1.076
// Rough Li-ion mapping (tweak if you want better curve):
const float BATT_EMPTY_V = 3.20f;  // 0%
const float BATT_FULL_V  = 4.20f;  // 100%

// Charger detect threshold (volts at the *pin* after its own divider)
const float CHARGE_DETECT_THRESH_V = 2.0f;

// --------- Timing ---------
const uint32_t PRINT_INTERVAL_MS  = 3000;   // 3 s
const uint32_t TOGGLE_INTERVAL_MS = 15000;  // 15 s

uint32_t lastPrintMs  = 0;
uint32_t lastToggleMs = 0;
bool     railOn       = true;   // start with 3.3V ON

// --------- Helpers ---------
float adcToVoltage(int raw)
{
  float v_pin  = (raw * ADC_REF_V) / ADC_MAX;
  float v_batt = v_pin * BATT_DIVIDER_RATIO;
  v_batt      *= BATT_CAL;                          // apply calibration
  return v_batt;
}

int voltageToPercent(float v)
{
  if (v <= BATT_EMPTY_V) return 0;
  if (v >= BATT_FULL_V)  return 100;

  float pct = (v - BATT_EMPTY_V) / (BATT_FULL_V - BATT_EMPTY_V) * 100.0f;
  if (pct < 0)   pct = 0;
  if (pct > 100) pct = 100;
  return (int)(pct + 0.5f);
}

bool isCharging()
{
  int   raw   = analogRead(PIN_CHARGE_SENSE);
  float v_pin = (raw * ADC_REF_V) / ADC_MAX;
  return (v_pin >= CHARGE_DETECT_THRESH_V);
}

// Control the 3.3V rail *and* make sure I2C pins don't backfeed when off
void apply3vRailState()
{
  if (railOn) {
    // Rail ON:
    //  - EN high (S8050 off -> EN pulled up)
    //  - I2C pins will be configured by the real app when TOF is used.
    digitalWrite(PIN_3V_CTRL, LOW);  // LOW = rail ON in your S8050 arrangement

    // For this test sketch we just leave SDA/SCL as plain inputs so they
    // don't fight anything the main code might do later.
    pinMode(I2C_SDA, INPUT);
    pinMode(I2C_SCL, INPUT);
  } else {
    // Rail OFF:
    //  - EN low (S8050 on -> EN pulled down)
    //  - Force I2C pins to INPUT_PULLDOWN so they sit at 0 V and
    //    can't ghost-power the unpowered peripherals.
    digitalWrite(PIN_3V_CTRL, HIGH); // HIGH = rail OFF

    pinMode(I2C_SDA, INPUT_PULLDOWN);
    pinMode(I2C_SCL, INPUT_PULLDOWN);
  }
}

void updateLed(bool charging, bool railOnNow)
{
  if (charging && railOnNow) {
    // Green: charging, rail ON
    leds[0] = CRGB::Green;
  } else if (charging && !railOnNow) {
    // Blue: charging, rail OFF
    leds[0] = CRGB::Blue;
  } else if (!charging && !railOnNow) {
    // Red: not charging, rail OFF
    leds[0] = CRGB::Red;
  } else {
    // Not charging, rail ON (extra state)
    leds[0] = CRGB::Yellow;
  }
  FastLED.show();
}

// --------- Setup ---------
void setup()
{
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("=== Power Test Sketch (with I2C rail handling) ===");

  // Make sure ADC can read up to 3.3V properly on ESP32-S3
  analogSetAttenuation(ADC_11db);

  pinMode(PIN_BATT_SENSE,   INPUT);         // analog pin
  pinMode(PIN_CHARGE_SENSE, INPUT);         // analog pin
  pinMode(PIN_3V_CTRL,      OUTPUT);

  // Start with I2C pins in a safe state
  pinMode(I2C_SDA, INPUT);
  pinMode(I2C_SCL, INPUT);

  // Initialize LED
  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(64);
  leds[0] = CRGB::Black;
  FastLED.show();

  // Start with rail ON
  railOn = true;
  apply3vRailState();

  lastPrintMs  = millis();
  lastToggleMs = millis();
}

// --------- Loop ---------
void loop()
{
  uint32_t now = millis();

  // 1) Toggle 3.3V rail every 15 seconds
  if (now - lastToggleMs >= TOGGLE_INTERVAL_MS) {
    lastToggleMs = now;
    railOn = !railOn;
    apply3vRailState();

    Serial.print("[TOGGLE] 3.3V rail is now ");
    Serial.println(railOn ? "ON" : "OFF");
  }

  // 2) Read battery and charging state every 3 seconds
  if (now - lastPrintMs >= PRINT_INTERVAL_MS) {
    lastPrintMs = now;

    int   rawBatt  = analogRead(PIN_BATT_SENSE);
    float vBatt    = adcToVoltage(rawBatt);
    int   battPct  = voltageToPercent(vBatt);
    bool  charging = isCharging();

    // Update LED according to current state
    updateLed(charging, railOn);

    Serial.print("[STATUS] Batt raw=");
    Serial.print(rawBatt);
    Serial.print("  V=");
    Serial.print(vBatt, 3);
    Serial.print(" V  ~");
    Serial.print(battPct);
    Serial.println("%");

    Serial.print("         Charging: ");
    Serial.print(charging ? "YES" : "NO");
    Serial.print(" |  3.3V rail: ");
    Serial.println(railOn ? "ON" : "OFF");
  }

  // Small yield
  delay(10);
}
