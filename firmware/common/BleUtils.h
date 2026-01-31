#pragma once

#include <NimBLEDevice.h>
#include <string>

// ================================================================================
// BLE Utils - Common BLE Setup Primitives
// ================================================================================
// This module owns ALL BLE setup primitives, characteristic creation helpers,
// common callback patterns, string/byte conversion, etc.
// Each sketch should define its own UUIDs/characteristics but use shared helper functions

// ================================================================================
// Characteristic Creation Helpers
// ================================================================================

// Create a characteristic with common properties
// service: BLE service to add characteristic to
// uuid: Characteristic UUID string
// properties: NIMBLE_PROPERTY flags (e.g., READ | NOTIFY)
// Returns: Created characteristic pointer (or nullptr on failure)
NimBLECharacteristic* bleCreateCharacteristic(
  NimBLEService* service,
  const char* uuid,
  uint32_t properties
);

// Set characteristic value from string
void bleSetValueString(NimBLECharacteristic* ch, const char* value);

// Set characteristic value from bytes
void bleSetValueBytes(NimBLECharacteristic* ch, const uint8_t* data, size_t len);

// Set characteristic value from uint16 (little-endian)
void bleSetValueUint16(NimBLECharacteristic* ch, uint16_t value);

// Set characteristic value from uint32 (little-endian)
void bleSetValueUint32(NimBLECharacteristic* ch, uint32_t value);

// Notify characteristic if client is connected
void bleNotifyIfConnected(NimBLECharacteristic* ch, bool clientConnected);

// ================================================================================
// Advertising Helpers
// ================================================================================

// Start advertising with service UUID
// advertising: BLE advertising object
// serviceUuid: Service UUID string
// Returns: true on success
bool bleStartAdvertising(NimBLEAdvertising* advertising, const char* serviceUuid);

// Add manufacturer data to advertising
// advertising: BLE advertising object
// mfgId: Manufacturer ID (first byte)
// deviceType: Device type (second byte)
// data: Additional data (up to 14 bytes)
// dataLen: Length of additional data
void bleAddManufacturerData(NimBLEAdvertising* advertising,
                            uint8_t mfgId,
                            uint8_t deviceType,
                            const uint8_t* data,
                            size_t dataLen);
