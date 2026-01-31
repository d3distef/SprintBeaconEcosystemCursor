# Fixing StoreProhibited Crash

## Problem

If you see `StoreProhibited` crash on boot, it means **TFT_eSPI is not configured correctly**.

The crash happens because TFT_eSPI tries to access SPI pins that aren't defined in `User_Setup_Select.h`, causing invalid memory access.

## Solution

**You MUST configure TFT_eSPI before the code will work!**

### Step 1: Copy Setup File

Copy this file:
```
firmware/WearableTagUWB/User_Setups/Setup_Waveshare_ESP32S3_1_69.h
```

To this location:
```
Arduino\libraries\TFT_eSPI\User_Setups\Setup_Waveshare_ESP32S3_1_69.h
```

**Create the `User_Setups` folder if it doesn't exist!**

### Step 2: Edit User_Setup_Select.h

Open:
```
Arduino\libraries\TFT_eSPI\User_Setup_Select.h
```

Find the section with setup includes (usually near the top). You'll see many commented lines.

**Uncomment ONLY this line:**
```cpp
#include <User_Setups/Setup_Waveshare_ESP32S3_1_69.h>
```

**Make sure ALL other includes are commented out!**

Example:
```cpp
// Only ONE line should be uncommented:
//#include <User_Setups/Setup1_ILI9341_ESP32.h>
//#include <User_Setups/Setup2_ST7735_ESP32.h>
// ... other setups ...
#include <User_Setups/Setup_Waveshare_ESP32S3_1_69.h>  // ← ONLY THIS ONE ACTIVE
// ... rest commented ...
```

### Step 3: Recompile

Close and reopen Arduino IDE, then recompile. The crash should be gone.

## Verification

After fixing, you should see:
- Serial output: "LCD Initialized successfully (240x280)"
- Red/Green/Blue test bars on screen
- "LCD OK" message

## Still Crashing?

1. **Double-check** `User_Setup_Select.h` - only ONE include should be uncommented
2. **Verify** the setup file exists in `TFT_eSPI\User_Setups\` folder
3. **Check** the filename matches exactly: `Setup_Waveshare_ESP32S3_1_69.h`
4. **Restart** Arduino IDE completely after making changes

## Why This Happens

TFT_eSPI uses compile-time pin definitions from `User_Setup_Select.h`. If no setup is selected, TFT_eSPI doesn't know which pins to use, leading to invalid memory access when `tft.init()` is called.
