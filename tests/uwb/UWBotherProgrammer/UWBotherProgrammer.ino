#include <HardwareSerial.h>

HardwareSerial UWB(1);

// Use your existing pins:
static const int UWB_TX_PIN = 43; // ESP32 TX -> Reyax RXD
static const int UWB_RX_PIN = 44; // ESP32 RX -> Reyax TXD

void setup() {
  Serial.begin(115200);
  UWB.begin(115200, SERIAL_8N1, UWB_RX_PIN, UWB_TX_PIN);
  Serial.println("UWB direct console ready. Type AT commands below.");
  Serial.println("Make sure Serial Monitor is 115200 baud and 'Newline' or 'Both NL & CR'.");
}

void loop() {
  // PC -> UWB
  while (Serial.available()) {
    char c = (char)Serial.read();
    UWB.write(c);
  }

  // UWB -> PC
  while (UWB.available()) {
    char c = (char)UWB.read();
    Serial.write(c);
  }
}
