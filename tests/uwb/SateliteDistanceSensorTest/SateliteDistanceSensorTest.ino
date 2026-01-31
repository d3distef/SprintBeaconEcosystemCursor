#include <Arduino.h>

static const int UWB_TX_PIN = 43; // ESP32 TX -> Reyax RXD
static const int UWB_RX_PIN = 44; // ESP32 RX -> Reyax TXD
const int PIN_3V_CTRL = 5;        // 3.3V rail control (to converter EN pin)
HardwareSerial UWBSerial(1);

void sendAT(const String &cmd, uint32_t waitMs = 200) {
  Serial.print(">> ");
  Serial.println(cmd);

  UWBSerial.print(cmd);
  UWBSerial.print("\r\n");      // CRLF required

  uint32_t start = millis();
  while (millis() - start < waitMs) {
    while (UWBSerial.available()) {
      char c = UWBSerial.read();
      Serial.write(c);
    }
  }
  Serial.println();
}

void pumpUwbInput() {
  while (UWBSerial.available()) {
    char c = UWBSerial.read();
    Serial.write(c);
  }
}

const char *NETWORK_ID  = "REYAX123";  // same as anchor
const char *TAG_ADDR    = "TAG00001";  // 8 chars, must match anchor's target

unsigned long lastSendMs = 0;
const unsigned long SEND_INTERVAL_MS = 1000; // how often TAG updates its data

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(PIN_3V_CTRL, OUTPUT);
  digitalWrite(PIN_3V_CTRL, HIGH);  // FORCE 3.3V RAIL ON
  delay(500);
  Serial.println();
  Serial.println("=== RYUW122 UWB TAG MVP ===");

  UWBSerial.begin(115200, SERIAL_8N1, UWB_RX_PIN, UWB_TX_PIN);
  delay(200);

  sendAT("AT", 800);
  delay(100);

  // Optional: clean reset
  sendAT("AT+FACTORY", 800);
  delay(500); // allow +RESET / +READY to come in

  sendAT("AT+RESET", 800);
  delay(500);

  // TAG mode (0, default, but set explicitly)
  sendAT("AT+MODE=0", 800);

  // Same network ID as anchor
  String cmd;
  cmd = "AT+NETWORKID=";
  cmd += NETWORK_ID;
  sendAT(cmd, 800);

  // Unique address for this TAG
  cmd = "AT+ADDRESS=";
  cmd += TAG_ADDR;
  sendAT(cmd, 800);

  // For MVP, leave TAGD at default 0,0 (RF always enabled):
  // AT+TAGD=0,0 is default; you got +ERR=3 earlier because values must be >=10ms.

  Serial.println("Tag init complete.");
}

void loop() {
  // Drain any unsolicited data (+TAG_RCV)
  pumpUwbInput();

  unsigned long now = millis();
  if (now - lastSendMs >= SEND_INTERVAL_MS) {
    lastSendMs = now;

    // Syntax:
    // AT+TAG_SEND=<Payload Length>,<Data>
    // Data stored in TAG and read by ANCHOR via AT+ANCHOR_SEND
    // 5 bytes: H E L L O
    String cmd = "AT+TAG_SEND=5,HELLO";
    sendAT(cmd, 800);

    // When the ANCHOR later issues AT+ANCHOR_SEND=TAG00001,4,PING
    // you should see on this TAG side:
    // +TAG_RCV=4,PING
  }
}
