#pragma once

#include <FastLED.h>
#include <stdint.h>

// ================================================================================
// LED Matrix 8x8 - Common LED Mapping + Shared Animations
// ================================================================================
// This module owns ALL LED mapping + shared animations.
// FastLED globals (leds array) remain in the sketch and are passed as parameters.

// Matrix geometry: 8x8 = 64 LEDs
constexpr uint8_t LED_MATRIX_SIZE = 64;

// ================================================================================
// Coordinate Mapping
// ================================================================================

// XY maps an (x,y) pixel position to the 1D LED array index (row-major)
inline uint16_t ledXY(uint8_t x, uint8_t y) {
  return (uint16_t)y * 8u + x;
}

// XYc is a "serpentine" mapping helper: on odd rows, LED order reverses
// This matters because many 8x8 matrices are wired in a zig-zag pattern
inline uint16_t ledXYc(uint8_t x, uint8_t y) {
  bool isOddRow = y & 0x01;
  if (isOddRow) {
    // Reverse direction on odd rows
    return (uint16_t)y * 8u + (7 - x);
  } else {
    // Normal direction on even rows
    return (uint16_t)y * 8u + x;
  }
}

// ================================================================================
// Status Pixel
// ================================================================================

// Show a single "status dot" immediately (useful during boot)
// leds: FastLED array (64 LEDs)
void ledShowStatusPixel(CRGB* leds, const CRGB& color);

// ================================================================================
// Shared Animations
// ================================================================================

// STANDBY animation: a moving blue horizontal line
// leds: FastLED array (64 LEDs)
// now: current time in milliseconds
void ledStandby(CRGB* leds, uint32_t now);

// RUNNING animation: green waves
// leds: FastLED array (64 LEDs)
// now: current time in milliseconds
void ledGreenWaves(CRGB* leds, uint32_t now);

// OTA animation: pulsing purple to indicate update mode
// leds: FastLED array (64 LEDs)
// now: current time in milliseconds
void ledOTAPulse(CRGB* leds, uint32_t now);

// Charging rings animation: Battery charging progress
// leds: FastLED array (64 LEDs)
// now: current time in milliseconds
// pct: battery percentage (0-100)
void ledChargingRings(CRGB* leds, uint32_t now, uint8_t pct);

// Fully charged animation: Slow blue pulse
// leds: FastLED array (64 LEDs)
// now: current time in milliseconds
void ledFullyCharged(CRGB* leds, uint32_t now);

// ================================================================================
// Role-Specific Animations
// ================================================================================

// "Fire" animation used for ARMED/COUNTDOWN phases (Anchor)
// leds: FastLED array (64 LEDs)
// now: current time in milliseconds
void ledFire(CRGB* leds, uint32_t now);

// FINISHED animation: rainbow (Anchor)
// leds: FastLED array (64 LEDs)
// now: current time in milliseconds
void ledRainbow(CRGB* leds, uint32_t now);

// Pairing mode animation: BLE pairing active (Tag)
// leds: FastLED array (64 LEDs)
// now: current time in milliseconds
void ledPairingMode(CRGB* leds, uint32_t now);
