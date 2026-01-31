#include "UwbReyax.h"

// ================================================================================
// Payload Contract Implementation
// ================================================================================

size_t formatStartAgeField(int32_t ageMs, char out[5]) {
  if (ageMs < 0) {
    // Sentinel: no start event
    strncpy(out, "-001", 4);
    out[4] = '\0';
    return 4;
  }
  
  // Clamp to 0-9999
  if (ageMs > 9999) ageMs = 9999;
  if (ageMs < 0) ageMs = 0;
  
  // Format as 4 digits, zero-padded (e.g., "0042")
  snprintf(out, 5, "%04u", (unsigned)ageMs);
  return 4;
}

int32_t parseStartAgeField(const char* in4) {
  if (!in4 || strlen(in4) < 4) {
    return -1;  // Invalid
  }
  
  // Check for sentinel
  if (strncmp(in4, "-001", 4) == 0) {
    return -1;  // No start event
  }
  
  // Validate: must be exactly 4 digits
  bool ok = true;
  for (int i = 0; i < 4; i++) {
    char ch = in4[i];
    if (ch < '0' || ch > '9') {
      ok = false;
      break;
    }
  }
  
  if (!ok) {
    return -1;  // Invalid format
  }
  
  // Parse as integer (0-9999)
  int32_t age = (int32_t)atoi(in4);
  if (age < 0) age = 0;
  if (age > 9999) age = 9999;
  
  return age;
}

// ================================================================================
// UART Line Reader Implementation
// ================================================================================

UwbLineReader::UwbLineReader(Stream& stream, size_t maxLineLen)
  : stream(stream), maxLineLen(maxLineLen) {
  line.reserve(maxLineLen);
}

bool UwbLineReader::poll() {
  while (stream.available()) {
    char c = (char)stream.read();
    
    if (c == '\r' || c == '\n') {
      if (line.length() > 0) {
        line.trim();
        return true;  // Complete line ready
      }
      // Empty line, continue
    } else {
      if (line.length() < maxLineLen) {
        line += c;
      }
      // If line is too long, silently truncate (prevent unbounded growth)
    }
  }
  
  return false;  // No complete line yet
}

// ================================================================================
// AT Command Implementation
// ================================================================================

bool uwbSendAT(Stream& stream, const String& cmd, uint32_t timeoutMs, bool waitForOK) {
  // Send command
  stream.print(cmd);
  stream.print("\r\n");
  
  uint32_t start = millis();
  String line;
  
  while (millis() - start < timeoutMs) {
    while (stream.available()) {
      char c = (char)stream.read();
      
      if (c == '\n') {
        line.trim();
        
        // Check for +READY (some modules output during boot)
        if (line.startsWith("+READY")) {
          return true;
        }
        
        if (waitForOK) {
          if (line.startsWith("+OK")) {
            return true;
          }
          if (line.startsWith("+ERR")) {
            return false;
          }
        } else {
          // If caller doesn't want strict +OK, any line counts as response
          return true;
        }
        
        line = "";
      } else if (c != '\r') {
        line += c;
      }
    }
  }
  
  // Timeout
  return false;
}

bool uwbSync(Stream& stream) {
  delay(500);  // Give module time after boot
  while (stream.available()) stream.read();  // Clear buffer
  
  for (int i = 0; i < 5; ++i) {
    if (uwbSendAT(stream, "AT", 500)) {
      return true;
    }
    delay(300);
  }
  
  return false;  // No response
}

bool uwbConfigure(Stream& stream, UwbRole role, const char* networkId, const char* address) {
  // Flush buffer
  while (stream.available()) stream.read();
  
  // Basic AT command
  if (!uwbSendAT(stream, "AT", 1000)) {
    return false;
  }
  
  // Set mode (0 = TAG, 1 = ANCHOR)
  String modeCmd = "AT+MODE=" + String((int)role);
  if (!uwbSendAT(stream, modeCmd, 1000)) {
    return false;
  }
  
  // Set network ID
  String netCmd = "AT+NETWORKID=" + String(networkId);
  if (!uwbSendAT(stream, netCmd, 1000)) {
    return false;
  }
  
  // Set address
  String addrCmd = "AT+ADDRESS=" + String(address);
  if (!uwbSendAT(stream, addrCmd, 1000)) {
    return false;
  }
  
  // Enable RSSI reporting
  if (!uwbSendAT(stream, "AT+RSSI=1", 1000)) {
    return false;
  }
  
  return true;
}

// ================================================================================
// Anchor-Specific Parsing
// ================================================================================

AnchorRcv parseAnchorRcv(const String& line) {
  AnchorRcv result = {};
  result.valid = false;
  
  // Find "+ANCHOR_RCV=" marker
  int idx = line.indexOf("+ANCHOR_RCV=");
  if (idx < 0) {
    return result;  // Not an ANCHOR_RCV line
  }
  
  // IMPORTANT: Keep idx+12 offset approach as starting point
  String rest = line.substring(idx + 12);
  rest.trim();
  
  // Expected format: <tagAddr>,<len>,<data>,<distance cm> (sometimes more fields)
  
  // Parse tagAddr
  int c1 = rest.indexOf(',');
  if (c1 < 0) return result;
  result.tagAddr = rest.substring(0, c1);
  result.tagAddr.trim();
  
  // Parse payloadLen
  int c2 = rest.indexOf(',', c1 + 1);
  if (c2 < 0) return result;
  String lenStr = rest.substring(c1 + 1, c2);
  lenStr.trim();
  result.payloadLen = lenStr.toInt();
  
  // Parse payload (data)
  int c3 = rest.indexOf(',', c2 + 1);
  if (c3 < 0) return result;
  result.payload = rest.substring(c2 + 1, c3);
  result.payload.trim();
  
  // Parse distance (optional, may be last field)
  int c4 = rest.indexOf(',', c3 + 1);
  String distToken = (c4 >= 0) ? rest.substring(c3 + 1, c4) : rest.substring(c3 + 1);
  distToken.trim();
  
  // Remove " cm" suffix if present
  int spacePos = distToken.indexOf(' ');
  if (spacePos > 0) {
    distToken = distToken.substring(0, spacePos);
  }
  
  result.distanceCm = distToken.toInt();
  result.hasDistance = (result.distanceCm >= 0 && result.distanceCm < 65535);
  
  // Validate payload length (should be 4 for start age field)
  if (result.payloadLen != 4) {
    // Warning but don't fail - allow parsing to continue
  }
  
  if (result.payload.length() < 4) {
    return result;  // Payload too short
  }
  
  // Extract exactly 4 chars (in case of extra noise)
  result.payload = result.payload.substring(0, 4);
  
  result.valid = true;
  return result;
}

// ================================================================================
// Tag-Specific Helpers
// ================================================================================

bool parseTagRcvDistance(const String& line, int32_t& distanceCm) {
  // Currently: Tag does not parse distance from responses
  // This is a placeholder for future implementation
  // If Tag receives lines containing distance, parse and return true
  (void)line;
  (void)distanceCm;
  return false;  // Not implemented yet
}

// ================================================================================
// UWB Command Protocol (Anchor → Tag)
// ================================================================================

bool parseUwbCommand(const String& payload, UwbCommand& outCommand, uint32_t& outParam) {
  outCommand = UwbCommand::NONE;
  outParam = 0;
  
  String p = payload;
  p.trim();
  if (p.length() == 0) return false;

  // --------------------------------------------------------------------------
  // Compact v1 (<= 5 chars) — REQUIRED for modules with very small payload limits
  //   C####  -> ARM_COUNTDOWN with #### milliseconds remaining (0000..9999)
  //   GO     -> GO
  //   RST    -> RESET
  // --------------------------------------------------------------------------
  if (p == "GO") {
    outCommand = UwbCommand::GO;
    return true;
  }
  if (p == "RST") {
    outCommand = UwbCommand::RESET;
    return true;
  }
  if (p.length() == 5 && p.charAt(0) == 'C') {
    bool ok = true;
    for (int i = 1; i < 5; i++) {
      char ch = p.charAt(i);
      if (ch < '0' || ch > '9') { ok = false; break; }
    }
    if (!ok) return false;
    outParam = (uint32_t)p.substring(1).toInt();
    outCommand = UwbCommand::ARM_COUNTDOWN;
    return (outParam <= 9999);
  }

  // --------------------------------------------------------------------------
  // Legacy (deprecated): "ARM:COUNT:<ms>", "ARM:GO", "ARM:RESET"
  // Keep support for backward compatibility with older anchors.
  // --------------------------------------------------------------------------
  if (!p.startsWith("ARM:")) return false;

  String rest = p.substring(4);  // Skip "ARM:"
  if (rest.startsWith("COUNT:")) {
    // Format: "ARM:COUNT:3271"
    String msStr = rest.substring(6);  // Skip "COUNT:"
    msStr.trim();
    outParam = (uint32_t)msStr.toInt();
    outCommand = UwbCommand::ARM_COUNTDOWN;
    return (outParam > 0 && outParam < 60000);  // legacy sanity check: 0-60s
  }
  if (rest == "GO") {
    outCommand = UwbCommand::GO;
    return true;
  }
  if (rest == "RESET") {
    outCommand = UwbCommand::RESET;
    return true;
  }

  return false;
}

size_t formatUwbCommand(UwbCommand command, uint32_t param, char* out, size_t outSize) {
  switch (command) {
    case UwbCommand::ARM_COUNTDOWN:
      // Compact v1 (<= 5 chars): C#### where #### is 0000..9999 ms remaining
      if (param > 9999) param = 9999;
      return snprintf(out, outSize, "C%04u", (unsigned)param);
    case UwbCommand::GO:
      // Compact v1 (<= 2 chars)
      return snprintf(out, outSize, "GO");
    case UwbCommand::RESET:
      // Compact v1 (<= 3 chars)
      return snprintf(out, outSize, "RST");
    default:
      return 0;
  }
}
