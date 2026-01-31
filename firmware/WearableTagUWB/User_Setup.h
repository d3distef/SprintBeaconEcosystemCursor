// ================================================================================
// TFT_eSPI User_Setup.h for Waveshare ESP32-S3 1.69" LCD (ST7789V2)
// ================================================================================
// 
// RECOMMENDED: Use User_Setup_Select.h method instead (see User_Setup_Select_Instructions.md)
// This allows you to keep multiple display configs without file swapping.
//
// ALTERNATIVE METHOD (if you prefer this approach):
// 1. Copy this file to your TFT_eSPI library folder:
//    Windows: C:\Users\<YourUsername>\Documents\Arduino\libraries\TFT_eSPI\
//    Mac: ~/Documents/Arduino/libraries/TFT_eSPI/
//    Linux: ~/Arduino/libraries/TFT_eSPI/
//
// 2. Replace the existing User_Setup.h (or rename the old one as backup)
//
// 3. Recompile your sketch
//
// ================================================================================

// Driver selection
#define ST7789_DRIVER      // Configure full options for driver

// Display dimensions
#define TFT_WIDTH  240
#define TFT_HEIGHT 280

// Pin configuration (matches pin_config.h)
#define TFT_MOSI 7
#define TFT_SCLK 6
#define TFT_CS   5
#define TFT_DC   4
#define TFT_RST  8
#define TFT_BL   15

// Backlight control
#define TFT_BACKLIGHT_ON HIGH  // Level to turn ON back-light (HIGH or LOW)

// SPI frequency
#define SPI_FREQUENCY  40000000      // 40MHz SPI speed
#define SPI_READ_FREQUENCY  20000000 // Reduced speed for reading
#define SPI_TOUCH_FREQUENCY  2500000 // Touch controller SPI speed

// ESP32-S3 specific (SPI mode, not parallel)
// Note: ESP32_PARALLEL is for parallel interface, not needed for SPI

// Fonts to be available
#define LOAD_GLCD   // Font 1. Original Adafruit 8 pixel font needs ~1820 bytes in FLASH
#define LOAD_FONT2  // Font 2. Small 16 pixel high font, needs ~3534 bytes in FLASH, 96 characters
#define LOAD_FONT4  // Font 4. Medium 26 pixel high font, needs ~5848 bytes in FLASH, 96 characters
#define LOAD_FONT6  // Font 6. Large 48 pixel font, needs ~2666 bytes in FLASH, only characters 1234567890:-.apm
#define LOAD_FONT7  // Font 7. 7 segment 48 pixel font, needs ~2438 bytes in FLASH, only characters 1234567890:.
#define LOAD_FONT8  // Font 8. Large 75 pixel font needs ~3256 bytes in FLASH, only characters 1234567890:-.
#define LOAD_GFXFF  // FreeFonts. Include access to the 48 Adafruit_GFX free fonts FF1 to FF48 and custom fonts

// Other options
#define SMOOTH_FONT

// Color order (ST7789 typically uses RGB)
#define TFT_RGB_ORDER TFT_RGB  // Colour order Red-Green-Blue
//#define TFT_RGB_ORDER TFT_BGR  // Colour order Blue-Green-Red

// DMA (if available)
//#define DMA_CHANNEL 1  // ESP32-S3 may support DMA
