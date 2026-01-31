#pragma once

// ================================================================================
// Board Pin Definitions - Waveshare ESP32-S3 Touch LCD 1.69"
// ================================================================================

// LCD Display (ST7789)
#define LCD_DC      4
#define LCD_CS      5
#define LCD_SCK     6
#define LCD_MOSI    7
#define LCD_RST     8
#define LCD_BL     15
#define LCD_WIDTH  240
#define LCD_HEIGHT 280

// I2C Bus (shared by Touch and IMU)
#define I2C_SDA    11
#define I2C_SCL    10

// Touch Controller (CST816T)
#define TP_RST     13
#define TP_INT     14

// UWB Module (UART)
#define UWB_RX     17
#define UWB_TX     18
#define UWB_BAUD   115200

// Button (BOOT button for OTA entry)
#define BTN_BOOT   0  // GPIO0 (BOOT button)
