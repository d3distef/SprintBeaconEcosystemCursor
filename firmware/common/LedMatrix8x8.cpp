#include "LedMatrix8x8.h"

// ================================================================================
// Status Pixel
// ================================================================================

void ledShowStatusPixel(CRGB* leds, const CRGB& color) {
  FastLED.clear();
  fill_solid(leds, LED_MATRIX_SIZE, CRGB::Black);
  leds[ledXY(0, 0)] = color;  // top-left pixel
  FastLED.show();
}

// ================================================================================
// Shared Animations
// ================================================================================

void ledStandby(CRGB* leds, uint32_t now) {
  fill_solid(leds, LED_MATRIX_SIZE, CRGB::Black);
  uint8_t row = (now / 250) % 8;
  const CRGB blue = CRGB(20, 100, 255);
  for (uint8_t x = 0; x < 8; ++x) {
    leds[ledXY(x, row)] = blue;
  }
}

void ledGreenWaves(CRGB* leds, uint32_t now) {
  fill_solid(leds, LED_MATRIX_SIZE, CRGB::Black);
  for (uint8_t y = 0; y < 8; y++) {
    for (uint8_t x = 0; x < 8; x++) {
      uint8_t v = (sin8((x * 32) + (now / 3)) + sin8((y * 48) + (now / 4))) / 2;
      leds[ledXY(x, y)] = CRGB(0, v, 0);
    }
  }
}

void ledOTAPulse(CRGB* leds, uint32_t now) {
  uint8_t v = beatsin8(12, 15, 180);
  CRGB purple = CRGB(v / 2, 0, v);
  fill_solid(leds, LED_MATRIX_SIZE, purple);
}

void ledChargingRings(CRGB* leds, uint32_t now, uint8_t pct) {
  fill_solid(leds, LED_MATRIX_SIZE, CRGB::Black);
  
  // Map percentage to maximum row level (0-7 for 8 rows)
  uint8_t maxRow = (pct * 8) / 100;
  if (maxRow > 7) maxRow = 7;
  
  // Calculate total cycle time: 2 seconds to bounce out and back
  uint32_t cycleMs = 2000;
  uint32_t elapsed = now % cycleMs;
  uint8_t currentRow;
  
  if (elapsed < cycleMs / 2) {
    // Going outward (0 → maxRow)
    currentRow = (elapsed * (maxRow + 1)) / (cycleMs / 2);
  } else {
    // Coming back inward (maxRow → 0)
    uint32_t returnElapsed = elapsed - (cycleMs / 2);
    currentRow = maxRow - ((returnElapsed * (maxRow + 1)) / (cycleMs / 2));
  }
  
  if (currentRow > maxRow) currentRow = maxRow;
  
  const CRGB blue = CRGB(0, 100, 255);
  
  // Light up one "ring line" across the matrix according to the mapping in ledXYc()
  for (uint8_t x = 0; x < 8; ++x) {
    leds[ledXYc(currentRow, x)] = blue;
  }
}

void ledFullyCharged(CRGB* leds, uint32_t now) {
  uint8_t v = beatsin8(8, 30, 200);
  CRGB blue = CRGB(0, v / 2, v);
  fill_solid(leds, LED_MATRIX_SIZE, blue);
}

// ================================================================================
// Role-Specific Animations
// ================================================================================

void ledFire(CRGB* leds, uint32_t now) {
  (void)now;  // Fire animation doesn't use 'now' directly
  static byte heat[8];
  for (int i = 0; i < 8; i++) heat[i] = qsub8(heat[i], random8(0, 30));
  if (random8() < 140) heat[0] = qadd8(heat[0], random8(120, 200));
  for (int k = 7; k >= 1; k--) heat[k] = (heat[k - 1] + heat[k]) / 2;
  for (uint8_t y = 0; y < 8; y++) {
    CRGB c = HeatColor(heat[y]);
    for (uint8_t x = 0; x < 8; x++) leds[ledXY(x, 7 - y)] = c;
  }
}

void ledRainbow(CRGB* leds, uint32_t now) {
  for (uint8_t y = 0; y < 8; y++) {
    for (uint8_t x = 0; x < 8; x++) {
      leds[ledXY(x, y)] = CHSV((x * 16 + y * 8 + (now / 10)) & 0xFF, 255, 255);
    }
  }
}

void ledPairingMode(CRGB* leds, uint32_t now) {
  (void)now;
  uint8_t v = beatsin8(20, 30, 200);  // Faster pulse than OTA
  CRGB purple = CRGB(v, 0, v);
  fill_solid(leds, LED_MATRIX_SIZE, purple);
}
