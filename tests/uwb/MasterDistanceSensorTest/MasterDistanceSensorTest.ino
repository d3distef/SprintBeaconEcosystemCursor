#include <Arduino.h>

static const int UWB_TX_PIN = 43; // ESP32 TX -> Reyax RXD
static const int UWB_RX_PIN = 44; // ESP32 RX -> Reyax TXD
static const int PIN_3V_CTRL = 5;
// Use UART1 on the ESP32-S3
HardwareSerial UWBSerial(1);

// Simple helper: send AT + CRLF and dump anything we get back
void sendAT(const String &cmd, uint32_t waitMs = 200) {
  Serial.print(">> ");
  Serial.println(cmd);

  UWBSerial.print(cmd);
  UWBSerial.print("\r\n");      // VERY IMPORTANT: NL + CR

  uint32_t start = millis();
  while (millis() - start < waitMs) {
    while (UWBSerial.available()) {
      char c = UWBSerial.read();
      Serial.write(c);          // just mirror raw response
    }
  }
  Serial.println();
}

// Continuously dump any unsolicited lines (+ANCHOR_RCV, etc.)
void pumpUwbInput() {
  while (UWBSerial.available()) {
    char c = UWBSerial.read();
    Serial.write(c);
  }
}

const char *NETWORK_ID   = "REYAX123";  // 8 chars
const char *ANCHOR_ADDR  = "ANCH0001";  // 8 chars
const char *TAG_ADDR     = "TAG00001";  // 8 chars (must match TAG sketch)

unsigned long lastPollMs = 0;
const unsigned long POLL_INTERVAL_MS = 1000; // how often to query TAG

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(PIN_3V_CTRL, OUTPUT);
  digitalWrite(PIN_3V_CTRL, LOW);  // FORCE 3.3V RAIL ON (inverted logic)
  gpio_hold_dis((gpio_num_t)PIN_3V_CTRL);
  delay(500);
  Serial.println();
  Serial.println("=== RYUW122 UWB ANCHOR MVP ===");

  // RX, TX
  UWBSerial.begin(115200, SERIAL_8N1, UWB_RX_PIN, UWB_TX_PIN);
  delay(200);

  // Basic init
  sendAT("AT", 800);
  delay(500);

  // Optional: clean reset
  sendAT("AT+FACTORY", 800);
  delay(500); // allow +RESET / +READY to come in

  // Optional: clean reset
  sendAT("AT+RESET", 800);
  delay(500); // allow +RESET / +READY to come in

  // Set ANCHOR mode (1)
  sendAT("AT+MODE=1", 800);

  // Same network ID on both modules
  String cmd;
  cmd = "AT+NETWORKID=";
  cmd += NETWORK_ID;
  sendAT(cmd, 800);

  // Unique address for this ANCHOR
  cmd = "AT+ADDRESS=";
  cmd += ANCHOR_ADDR;
  sendAT(cmd, 800);

  // Optional: use default channel/bandwidth; they already have good defaults.
  // If you want explicit:
  // sendAT("AT+CHANNEL=5,0", 300);  // ch 5 (6.4896 GHz)
  // sendAT("AT+BANDWIDTH=1", 300);  // 6.8 Mbps

  Serial.println("Anchor init complete.");
}

void loop() {
  // Always drain any unsolicited RX (e.g. +ANCHOR_RCV)
  pumpUwbInput();

  // Periodically poll TAG and send a small payload "PING"
  unsigned long now = millis();
  if (now - lastPollMs >= POLL_INTERVAL_MS) {
    lastPollMs = now;

    // Syntax:
    // AT+ANCHOR_SEND=<TAG Address>,<Payload Length>,<Data>
    // Payload length must match Data length (ASCII).
    String cmd = "AT+ANCHOR_SEND=";
    cmd += TAG_ADDR;
    cmd += ",4,PING";  // 4 bytes: P I N G

    sendAT(cmd, 800);

    // After this, if the TAG previously called AT+TAG_SEND,
    // you should see something like:
    // +ANCHOR_RCV=TAG00001,5,HELLO,40 cm
    // printed on Serial.
  }
}
