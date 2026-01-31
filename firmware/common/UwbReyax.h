#pragma once

#include <Arduino.h>
#include <Stream.h>

// ================================================================================
// UWB REYAX Module - Common UWB/REYAX Responsibilities
// ================================================================================
// This module owns ALL UWB/REYAX responsibilities:
// - AT command sending
// - UART line reading
// - Payload formatting/parsing
// - Distance parsing
// - Role-specific parsing (Anchor +ANCHOR_RCV parsing)

// UWB Role (for configuration)
enum class UwbRole : uint8_t {
  TAG = 0,    // TAG mode (AT+MODE=0)
  ANCHOR = 1  // ANCHOR mode (AT+MODE=1)
};

// Payload contract: 4 ASCII characters
// "0000".."9999" = start age in milliseconds (clamped to 9.999s)
// "-001" = no start event (sentinel)

// Format start age field (4 ASCII chars)
// Returns: number of characters written (should be 4)
// Output: out[5] must be provided (4 chars + null terminator)
size_t formatStartAgeField(int32_t ageMs, char out[5]);

// Parse start age field (4 ASCII chars)
// Returns: age in ms (0-9999) or -1 if sentinel "-001" or invalid
int32_t parseStartAgeField(const char* in4);

// ================================================================================
// UART Line Reader
// ================================================================================
// Shared line reader for both Tag and Anchor
// Reads from Stream and yields complete lines (trimmed)

class UwbLineReader {
public:
  UwbLineReader(Stream& stream, size_t maxLineLen = 256);
  
  // Call this in loop() to accumulate lines
  // Returns: true if a complete line was read, false otherwise
  bool poll();
  
  // Get the current line (only valid after poll() returns true)
  const String& getLine() const { return line; }
  
  // Clear the current line
  void clear() { line = ""; }

private:
  Stream& stream;
  String line;
  size_t maxLineLen;
};

// ================================================================================
// AT Command Interface
// ================================================================================

// Send AT command to UWB module
// stream: HardwareSerial or other Stream
// cmd: AT command string (without \r\n)
// timeoutMs: maximum time to wait for response
// waitForOK: if true, wait for +OK/+ERR; if false, return after first line
// Returns: true on success (+OK or +READY), false on error or timeout
bool uwbSendAT(Stream& stream, const String& cmd, uint32_t timeoutMs = 2000, bool waitForOK = true);

// Synchronize with UWB module (basic "are you alive?" handshake)
// Returns: true if module responds, false on timeout
bool uwbSync(Stream& stream);

// Configure UWB module with network settings
// role: TAG or ANCHOR
// networkId: UWB network ID string (e.g., "REYAX123")
// address: Device UWB address (e.g., "TAG00001" or "ANCH0001")
// Returns: true on success
bool uwbConfigure(Stream& stream, UwbRole role, const char* networkId, const char* address);

// ================================================================================
// Anchor-Specific Parsing
// ================================================================================

// Parsed result from +ANCHOR_RCV line
struct AnchorRcv {
  String tagAddr;
  int payloadLen;
  String payload;      // 4 ASCII chars (start age field)
  int distanceCm;
  bool hasDistance;
  bool valid;          // true if parsing succeeded
};

// Parse +ANCHOR_RCV=<tagAddr>,<len>,<data>,<distance> line
// IMPORTANT: Uses idx+12 offset approach (line.substring(idx+12)) as starting point
// Returns: AnchorRcv struct with parsed fields (valid=true on success)
AnchorRcv parseAnchorRcv(const String& line);

// ================================================================================
// Tag-Specific Helpers
// ================================================================================

// Check if a received line contains distance information
// Currently: Tag does not parse distance, but this provides a hook for future parsing
// Returns: true if distance was found and parsed, false otherwise
// If true, distanceCm is updated
bool parseTagRcvDistance(const String& line, int32_t& distanceCm);

// ================================================================================
// UWB Command Protocol (Anchor → Tag)
// ================================================================================
// Per REYAX RYUW122 manual:
// - Payload Length max is 12 bytes for AT+ANCHOR_SEND / AT+TAG_SEND
// - Payload length difference between Anchor and Tag must not exceed 3 bytes,
//   otherwise distance may not be calculated (pad if needed).
//
// We intentionally use compact ASCII commands (<= 5 chars) so:
// - We stay well under the 12-byte limit
// - With Tag→Anchor packets fixed at 4 bytes, the delta stays <= 3
//
// Commands are sent as compact ASCII payloads:
//   - "C####" (5 chars) : countdown ms remaining, 0000..9999
//   - "GO"              : transition to GO/RUNNING
//   - "RST"             : reset to standby
//
// Legacy (deprecated, still parsed for compatibility):
//   - "ARM:COUNT:<ms>", "ARM:GO", "ARM:RESET"

enum class UwbCommand : uint8_t {
  NONE = 0,
  ARM_COUNTDOWN,  // "ARM:COUNT:<ms>"
  GO,              // "ARM:GO"
  RESET            // "ARM:RESET"
};

// Parse UWB command from received payload
// payload: The data field from +TAG_RCV or +ANCHOR_RCV
// outCommand: Output command type
// outParam: Output parameter (for COUNTDOWN, this is the duration in ms)
// Returns: true if a valid command was parsed
bool parseUwbCommand(const String& payload, UwbCommand& outCommand, uint32_t& outParam);

// Format UWB command for sending
// command: Command type
// param: Optional parameter (for COUNTDOWN)
// out: Output buffer (must be at least 16 bytes)
// Returns: number of characters written
size_t formatUwbCommand(UwbCommand command, uint32_t param, char* out, size_t outSize);
