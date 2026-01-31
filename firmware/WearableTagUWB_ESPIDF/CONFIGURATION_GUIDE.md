# Configuration Guide - WearableTagUWB ESP-IDF

This guide walks you through configuring WiFi credentials and debug settings before building the project.

## Prerequisites

- ESP-IDF environment set up and activated
- Terminal/command prompt ready with ESP-IDF environment loaded

## Step-by-Step Configuration

### Method 1: Using `idf.py menuconfig` (Recommended)

#### Step 1: Open Terminal in Project Directory

1. Open a terminal/command prompt
2. Navigate to the project directory:
   ```bash
   cd "C:\Sprint Beacon\firmware\WearableTagUWB_ESPIDF"
   ```

#### Step 2: Activate ESP-IDF Environment

If you haven't already activated ESP-IDF:

**Windows (PowerShell):**
```powershell
# Navigate to your ESP-IDF installation directory
cd C:\Espressif\frameworks\esp-idf-v5.x  # Adjust path to your ESP-IDF installation
.\export.ps1
```

**Windows (Command Prompt):**
```cmd
cd C:\Espressif\frameworks\esp-idf-v5.x  # Adjust path to your ESP-IDF installation
export.bat
```

**Linux/Mac:**
```bash
. $HOME/esp/esp-idf/export.sh  # Adjust path to your ESP-IDF installation
```

#### Step 3: Navigate Back to Project Directory

```bash
cd "C:\Sprint Beacon\firmware\WearableTagUWB_ESPIDF"
```

#### Step 4: Set Target (ESP32-S3)

```bash
idf.py set-target esp32s3
```

#### Step 5: Open Menuconfig

```bash
idf.py menuconfig
```

This will open a text-based menu interface.

#### Step 6: Navigate to Configuration Menu

1. Use arrow keys to navigate
2. Navigate to: **"WearableTagUWB Configuration"**
   - This menu should be near the top level or under "Component config"
   - Press `Enter` to enter the menu

#### Step 7: Configure WiFi Settings

Inside "WearableTagUWB Configuration":

1. **WiFi SSID**:
   - Use arrow keys to highlight `(WIFI_SSID) WiFi SSID`
   - Press `Enter` to edit
   - Type your WiFi network name (SSID)
   - Press `Enter` to confirm

2. **WiFi Password**:
   - Use arrow keys to highlight `(WIFI_PASSWORD) WiFi Password`
   - Press `Enter` to edit
   - Type your WiFi password
   - Press `Enter` to confirm

#### Step 8: Configure Debug Mode

1. **Debug Mode**:
   - Use arrow keys to highlight `(DEBUG_MODE) Debug Mode`
   - Press `Enter` to edit
   - Choose one of:
     - `0` = No debug output
     - `1` = Serial/UART debug only (recommended for development)
     - `2` = Serial + Web logger (enables `/log` endpoint)
   - Press `Enter` to confirm

#### Step 9: Configure mDNS Hostname (Optional)

1. **mDNS Hostname**:
   - Use arrow keys to highlight `(MDNS_HOSTNAME) mDNS Hostname`
   - Press `Enter` to edit
   - Default is "sprint-tag" (you can change if needed)
   - Press `Enter` to confirm

#### Step 10: Save and Exit

1. Press `S` to save the configuration
2. Press `Q` to quit menuconfig

### Method 2: Using VS Code ESP-IDF Extension

If you're using VS Code with the ESP-IDF extension:

1. **Open Command Palette**: `Ctrl+Shift+P` (Windows/Linux) or `Cmd+Shift+P` (Mac)
2. **Type**: `ESP-IDF: SDK Configuration editor (menuconfig)`
3. **Select** the command
4. Follow steps 6-10 from Method 1 above

### Method 3: Direct Edit (Advanced)

You can also edit the configuration directly, but this is not recommended for first-time setup:

1. Open `sdkconfig` file in the project root
2. Find and edit:
   ```
   CONFIG_WIFI_SSID="your_ssid"
   CONFIG_WIFI_PASSWORD="your_password"
   CONFIG_DEBUG_MODE=1
   CONFIG_MDNS_HOSTNAME="sprint-tag"
   ```

## Verification

After configuration, you can verify your settings:

1. Check `sdkconfig` file - it should contain your configured values
2. Or run `idf.py menuconfig` again and verify the values are set

## Building After Configuration

Once configured, build the project:

```bash
idf.py build
```

## Troubleshooting

### Menuconfig Not Showing "WearableTagUWB Configuration"

- Make sure you're in the project root directory
- Run `idf.py set-target esp32s3` first
- Check that `main/Kconfig.projbuild` exists

### Configuration Not Saving

- Make sure you press `S` to save before quitting
- Check that you have write permissions in the project directory

### WiFi Credentials Not Working

- Verify SSID and password are correct (case-sensitive)
- Check that your WiFi network is 2.4GHz (ESP32-S3 doesn't support 5GHz)
- Ensure the network uses WPA2 or WPA (not WEP or open)

## Default Values

If you don't configure these settings, the defaults are:
- **WIFI_SSID**: "myssid"
- **WIFI_PASSWORD**: "mypassword"
- **DEBUG_MODE**: 1 (Serial only)
- **MDNS_HOSTNAME**: "sprint-tag"

## Next Steps

After configuration:
1. Build: `idf.py build`
2. Flash: `idf.py flash`
3. Monitor: `idf.py monitor`

Or combine: `idf.py flash monitor`
