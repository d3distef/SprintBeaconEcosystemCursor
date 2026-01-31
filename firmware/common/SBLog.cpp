#include "SBLog.h"
#include "SBLogPage.h"

#include <WebSocketsServer.h>
#include <stdarg.h>

static WebServer*        g_server = nullptr;
static WebSocketsServer* g_ws     = nullptr;

static String   g_deviceName = "esp32";
static bool     g_serialOn   = true;
static SBLogLevel g_minLevel = SBLogLevel::Debug;

static uint8_t* g_ring       = nullptr;
static size_t   g_ringCap    = 0;
static size_t   g_ringHead   = 0;   // next write index
static bool     g_ringFull   = false;

// outgoing coalescing buffer
static String   g_outChunk;
static uint32_t g_lastSendMs = 0;

// stats
static volatile uint32_t g_dropped    = 0;
static volatile uint32_t g_linesSent  = 0;
static volatile uint32_t g_clients    = 0;

// messages/sec calculation
static uint32_t g_mpsCounter = 0;
static uint32_t g_mpsLastMs  = 0;
static uint32_t g_mps        = 0;

static inline char levelChar(SBLogLevel lvl) {
  switch (lvl) {
    case SBLogLevel::Debug: return 'D';
    case SBLogLevel::Info:  return 'I';
    case SBLogLevel::Warn:  return 'W';
    case SBLogLevel::Error: return 'E';
    default:                return '?';
  }
}

static inline bool levelAllowed(SBLogLevel lvl) {
  return (uint8_t)lvl >= (uint8_t)g_minLevel && g_minLevel != SBLogLevel::None;
}

static void ringAppendBytes(const uint8_t* data, size_t len) {
  if (!g_ring || g_ringCap == 0 || len == 0) return;

  // If input bigger than ring, keep only last part
  if (len >= g_ringCap) {
    data += (len - g_ringCap);
    len = g_ringCap;
    g_ringHead = 0;
    g_ringFull = true;
  }

  // Write with wrap
  size_t first = min(len, g_ringCap - g_ringHead);
  memcpy(g_ring + g_ringHead, data, first);
  g_ringHead = (g_ringHead + first) % g_ringCap;
  if (first < len) {
    size_t rem = len - first;
    memcpy(g_ring + g_ringHead, data + first, rem);
    g_ringHead = (g_ringHead + rem) % g_ringCap;
  }

  // Determine full
  if (len > 0) {
    if (g_ringFull) return;
    // If head wrapped past origin, we’re full-ish; easier: track by a sentinel:
    // We'll mark full once we wrap at least once.
    // That happens when writing crosses end or when head becomes 0 after advancing.
    if (first < len || g_ringHead == 0) g_ringFull = true;
  }
}

static void ringAppendString(const String& s) {
  ringAppendBytes((const uint8_t*)s.c_str(), s.length());
}

static void sendStatsFrame() {
  if (!g_ws) return;

  // build JSON stats; send as special prefixed string so JS can parse
  char buf[256];
  uint32_t up = millis();
  float upS = (float)up / 1000.0f;

  snprintf(buf, sizeof(buf),
           "__SBSTAT__{\"device\":\"%s\",\"clients\":%u,\"mps\":%u,\"dropped\":%u,\"heap\":%u,\"uptime\":\"%.1fs\"}",
           g_deviceName.c_str(),
           (unsigned)g_clients,
           (unsigned)g_mps,
           (unsigned)g_dropped,
           (unsigned)ESP.getFreeHeap(),
           upS);

  g_ws->broadcastTXT((uint8_t*)buf, strlen(buf));
}

static void handleLogPage() {
  if (!g_server) return;
  g_server->send(200, "text/html", FPSTR(SBLOG_HTML));
}

static void handleLogBuf() {
  if (!g_server || !g_ring) return;

  g_server->setContentLength(CONTENT_LENGTH_UNKNOWN);
  g_server->send(200, "text/plain", "");

  // Stream ring in correct order
  if (!g_ringFull) {
    // content is [0 .. head)
    if (g_ringHead > 0) {
      g_server->sendContent((const char*)g_ring, g_ringHead);
    }
    return;
  }

  // full: content is [head .. end) then [0 .. head)
  size_t tailLen = g_ringCap - g_ringHead;
  if (tailLen) g_server->sendContent((const char*)g_ring + g_ringHead, tailLen);
  if (g_ringHead) g_server->sendContent((const char*)g_ring, g_ringHead);
}

static void wsEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  (void)payload; (void)length;
  if (!g_ws) return;

  switch (type) {
    case WStype_CONNECTED:
      g_clients = g_ws->connectedClients();
      sendStatsFrame();
      break;
    case WStype_DISCONNECTED:
      g_clients = g_ws->connectedClients();
      sendStatsFrame();
      break;
    default:
      break;
  }
}

void sbLogBegin(WebServer& server, const char* deviceName, uint16_t wsPort, size_t ringBytes) {
  g_server = &server;
  g_deviceName = deviceName ? deviceName : "esp32";

  // Ring buffer allocate
  if (g_ring) {
    free(g_ring);
    g_ring = nullptr;
  }
  g_ringCap  = max((size_t)2048, ringBytes);
  g_ring     = (uint8_t*)malloc(g_ringCap);
  g_ringHead = 0;
  g_ringFull = false;

  // WS server
  if (g_ws) {
    delete g_ws;
    g_ws = nullptr;
  }
  g_ws = new WebSocketsServer(wsPort);
  g_ws->begin();
  g_ws->onEvent(wsEvent);

  // routes on your existing server (port 80)
  server.on("/log",     handleLogPage);
  server.on("/log/buf", handleLogBuf);

  // initial stats timer baselines
  g_mpsLastMs = millis();
  g_lastSendMs = millis();

  // Put a boot banner into buffer
  sbLogPrintf(SBLogLevel::Info, "SBLOG", "Logger online. Open http://%s.local/log (or /log by IP). WS port %u",
              g_deviceName.c_str(), (unsigned)wsPort);
}

void sbLogLoop() {
  if (!g_ws) return;

  g_ws->loop();

  // update msgs/sec every 1s
  uint32_t now = millis();
  if (now - g_mpsLastMs >= 1000) {
    g_mps = g_mpsCounter;
    g_mpsCounter = 0;
    g_mpsLastMs = now;
    sendStatsFrame();
  }

  // Coalesced sending every ~50ms or when chunk big
  const uint32_t SEND_INTERVAL_MS = 50;
  const size_t   MAX_CHUNK_BYTES  = 1200;  // keep frames reasonable

  if (g_outChunk.length() > 0) {
    if ((now - g_lastSendMs) >= SEND_INTERVAL_MS || g_outChunk.length() >= MAX_CHUNK_BYTES) {
      // best-effort broadcast
      bool ok = g_ws->broadcastTXT(g_outChunk);
      if (!ok) {
        // broadcastTXT returns bool in newer versions; if yours returns void, remove ok logic
        g_dropped++;
      }
      g_outChunk = "";
      g_lastSendMs = now;
    }
  }
}

void sbLogEnableSerial(bool on) { g_serialOn = on; }
void sbLogSetMinLevel(SBLogLevel lvl) { g_minLevel = lvl; }
SBLogLevel sbLogGetMinLevel() { return g_minLevel; }

uint32_t sbLogDropped() { return g_dropped; }
uint32_t sbLogClientCount() { return g_clients; }
uint32_t sbLogLinesSent() { return g_linesSent; }

void sbLogPrintf(SBLogLevel lvl, const char* tag, const char* fmt, ...) {
  if (!levelAllowed(lvl)) return;

  // format user message
  char msg[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);

  // build final line: [12.345s][I][TAG] message
  char line[360];
  float upS = (float)millis() / 1000.0f;
  snprintf(line, sizeof(line), "[%.3fs][%c][%s] %s\n", upS, levelChar(lvl), tag ? tag : "GEN", msg);

  // Serial out
  if (g_serialOn) {
    Serial.print(line);
  }

  // Ring buffer
  ringAppendBytes((const uint8_t*)line, strlen(line));

  // Outgoing chunk (coalesce)
  if (g_ws && g_clients > 0) {
    // If chunk is growing too large, drop to avoid RAM blow-ups
    // (still kept in ring buffer)
    const size_t MAX_ACCUM = 8192;
    if (g_outChunk.length() < MAX_ACCUM) {
      g_outChunk += line;
      g_mpsCounter++;
      g_linesSent++;
    } else {
      g_dropped++;
    }
  } else {
    // no clients; still count for msgs/sec? (we won’t)
  }
}
