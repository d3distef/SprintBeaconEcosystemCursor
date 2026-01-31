#include "BleUtils.h"

// ================================================================================
// Characteristic Creation Helpers
// ================================================================================

NimBLECharacteristic* bleCreateCharacteristic(
  NimBLEService* service,
  const char* uuid,
  uint32_t properties) {
  if (!service) return nullptr;
  return service->createCharacteristic(uuid, properties);
}

void bleSetValueString(NimBLECharacteristic* ch, const char* value) {
  if (!ch || !value) return;
  ch->setValue((uint8_t*)value, strlen(value));
}

void bleSetValueBytes(NimBLECharacteristic* ch, const uint8_t* data, size_t len) {
  if (!ch || !data) return;
  ch->setValue(data, len);
}

void bleSetValueUint16(NimBLECharacteristic* ch, uint16_t value) {
  if (!ch) return;
  ch->setValue((uint8_t*)&value, 2);
}

void bleSetValueUint32(NimBLECharacteristic* ch, uint32_t value) {
  if (!ch) return;
  ch->setValue((uint8_t*)&value, 4);
}

void bleNotifyIfConnected(NimBLECharacteristic* ch, bool clientConnected) {
  if (!ch || !clientConnected) return;
  ch->notify();
}

// ================================================================================
// Advertising Helpers
// ================================================================================

bool bleStartAdvertising(NimBLEAdvertising* advertising, const char* serviceUuid) {
  if (!advertising || !serviceUuid) return false;
  advertising->addServiceUUID(serviceUuid);
  advertising->start();
  return true;
}

void bleAddManufacturerData(NimBLEAdvertising* advertising,
                            uint8_t mfgId,
                            uint8_t deviceType,
                            const uint8_t* data,
                            size_t dataLen) {
  if (!advertising) return;
  
  uint8_t mfgData[16];
  mfgData[0] = mfgId;
  mfgData[1] = deviceType;
  
  size_t copyLen = (dataLen > 14) ? 14 : dataLen;
  if (data && copyLen > 0) {
    memcpy(mfgData + 2, data, copyLen);
  }
  
  // Pad remaining bytes with zeros
  for (size_t i = 2 + copyLen; i < 16; i++) {
    mfgData[i] = 0;
  }
  
  advertising->setManufacturerData(std::string((char*)mfgData, 16));
}
