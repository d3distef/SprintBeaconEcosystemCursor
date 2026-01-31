# TFT_eSPI User_Setup_Select.h Configuration

## Why Use User_Setup_Select.h?

This method allows you to keep **multiple display configurations** without swapping files. Perfect when you work with different screens!

## Setup Steps

### 1. Copy the Setup File

Copy `User_Setups/Setup_Waveshare_ESP32S3_1_69.h` to:
```
Arduino\libraries\TFT_eSPI\User_Setups\Setup_Waveshare_ESP32S3_1_69.h
```

**Note**: If the `User_Setups` folder doesn't exist, create it.

### 2. Edit User_Setup_Select.h

Open: `Arduino\libraries\TFT_eSPI\User_Setup_Select.h`

Find the section with setup file includes (usually near the top). You'll see many commented-out lines like:
```cpp
//#include <User_Setups/Setup1_ILI9341_ESP32.h>
//#include <User_Setups/Setup2_ST7735_ESP32.h>
// ... etc
```

**Uncomment the line for this display:**
```cpp
#include <User_Setups/Setup_Waveshare_ESP32S3_1_69.h>
```

**Comment out or remove any other active includes** (there should only be one active).

### 3. Example User_Setup_Select.h

Your `User_Setup_Select.h` should look like this:

```cpp
// Only ONE line should be uncommented below:
//#include <User_Setups/Setup1_ILI9341_ESP32.h>
//#include <User_Setups/Setup2_ST7735_ESP32.h>
// ... other setups commented out ...
#include <User_Setups/Setup_Waveshare_ESP32S3_1_69.h>  // ← This one active
// ... rest commented out ...
```

### 4. Recompile

Recompile your sketch. TFT_eSPI will use the selected setup file.

## Switching Between Displays

When you want to work on a different display:

1. Open `User_Setup_Select.h`
2. Comment out the current active line
3. Uncomment the line for your other display
4. Recompile

**No file swapping needed!** All your display configs stay in the `User_Setups/` folder.

## Verification

After setup, you should see:
- Red/Green/Blue test bars on boot
- "LCD OK" message on screen
- Serial output: "LCD Initialized (240x280)"

## Troubleshooting

**File not found error?**
- Make sure the file is in `TFT_eSPI\User_Setups\` folder (not `TFT_eSPI\User_Setup\`)
- Check the filename matches exactly: `Setup_Waveshare_ESP32S3_1_69.h`

**Wrong display?**
- Verify only ONE `#include` line is uncommented in `User_Setup_Select.h`
- Check the filename in the include matches your setup file

**Still blank screen?**
- Check Serial monitor for LCD initialization messages
- Verify backlight pin 15 is HIGH
- Try reducing SPI frequency in the setup file (change 40000000 to 20000000)
