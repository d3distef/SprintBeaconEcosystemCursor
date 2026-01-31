#pragma once
#include <Arduino.h>
#include <WebServer.h>

// Optional: enable debug logs (D) at compile time
#ifndef SBLOG_ENABLE_DEBUG
#define SBLOG_ENABLE_DEBUG 1
#endif

enum class SBLogLevel : uint8_t {
  Debug = 0,
  Info  = 1,
  Warn  = 2,
  Error = 3,
  None  = 4
};

void sbLogBegin(WebServer& server,
                const char* deviceName,
                uint16_t wsPort = 81,
                size_t ringBytes = 32 * 1024);

void sbLogLoop();

void sbLogEnableSerial(bool on);
void sbLogSetMinLevel(SBLogLevel lvl);
SBLogLevel sbLogGetMinLevel();

void sbLogPrintf(SBLogLevel lvl, const char* tag, const char* fmt, ...) __attribute__((format(printf, 3, 4)));

// Helpers
uint32_t sbLogDropped();
uint32_t sbLogClientCount();
uint32_t sbLogLinesSent();

// Macros
#if SBLOG_ENABLE_DEBUG
  #define SB_LOGD(tag, fmt, ...) sbLogPrintf(SBLogLevel::Debug, tag, fmt, ##__VA_ARGS__)
#else
  #define SB_LOGD(tag, fmt, ...) do{}while(0)
#endif

#define SB_LOGI(tag, fmt, ...) sbLogPrintf(SBLogLevel::Info,  tag, fmt, ##__VA_ARGS__)
#define SB_LOGW(tag, fmt, ...) sbLogPrintf(SBLogLevel::Warn,  tag, fmt, ##__VA_ARGS__)
#define SB_LOGE(tag, fmt, ...) sbLogPrintf(SBLogLevel::Error, tag, fmt, ##__VA_ARGS__)
