# Menuconfig Configuration Checklist

## Required Configuration

### 1. WearableTagUWB Configuration (Custom Menu)
**Location**: Top level → "WearableTagUWB Configuration"

#### WiFi SSID
- **Setting**: `(WIFI_SSID) WiFi SSID`
- **Action**: Enter your WiFi network name
- **Example**: `"MyWiFiNetwork"`
- **Required**: Yes (for WiFi STA mode)

#### WiFi Password
- **Setting**: `(WIFI_PASSWORD) WiFi Password`
- **Action**: Enter your WiFi password
- **Example**: `"mypassword123"`
- **Required**: Yes (for WiFi STA mode)

#### Debug Mode
- **Setting**: `(DEBUG_MODE) Debug Mode`
- **Options**:
  - `0` = No debug output
  - `1` = Serial/UART debug only (recommended for development)
  - `2` = Serial + Web logger (enables `/log` endpoint)
- **Recommended**: `1` for development, `0` for production
- **Required**: No (defaults to 1)

#### mDNS Hostname
- **Setting**: `(MDNS_HOSTNAME) mDNS Hostname`
- **Default**: `"sprint-tag"`
- **Action**: Change only if you want a different hostname
- **Required**: No

### 2. Component config → mDNS (Optional but Recommended)
**Location**: Component config → mDNS

#### Enable mDNS
- **Setting**: `[*] mDNS`
- **Action**: Enable this checkbox
- **Why**: Allows accessing device via `sprint-tag.local` instead of IP address
- **Required**: No (but recommended)

#### Max Services
- **Setting**: `(MDNS_MAX_SERVICES) Maximum number of services`
- **Default**: `10`
- **Action**: Keep default unless you need more
- **Required**: No

### 3. Partition Table (Already Configured)
**Location**: Partition Table

- **Status**: Already set via `sdkconfig.defaults`
- **File**: `partitions.csv`
- **Action**: No changes needed unless you want to modify partitions

### 4. Serial Flasher Config (If Flashing)
**Location**: Serial flasher config

#### Default Serial Port
- **Setting**: `(FLASHER_SERIAL_PORT) Default serial port`
- **Action**: Set to your COM port (e.g., `COM3` on Windows, `/dev/ttyUSB0` on Linux)
- **Required**: Only if using `idf.py flash` without `-p` flag

#### Default Baud Rate
- **Setting**: `(FLASHER_BAUD) Default baud rate`
- **Default**: `921600`
- **Action**: Keep default unless you have issues
- **Required**: No

## Optional Configuration

### WiFi Configuration (Advanced)
**Location**: Component config → Wi-Fi

- Most settings can be left at defaults
- Only modify if you have specific WiFi requirements

### HTTP Server Configuration (Advanced)
**Location**: Component config → HTTP Server

- **Max URI Length**: Default is usually fine
- **Max Request Header Length**: Default is usually fine
- Only modify if you need larger endpoints

## Configuration Steps

1. **Open menuconfig**:
   ```bash
   idf.py menuconfig
   ```

2. **Navigate to "WearableTagUWB Configuration"**:
   - Use arrow keys to navigate
   - Press Enter to enter menu

3. **Set WiFi SSID**:
   - Highlight `(WIFI_SSID) WiFi SSID`
   - Press Enter
   - Type your SSID
   - Press Enter to confirm

4. **Set WiFi Password**:
   - Highlight `(WIFI_PASSWORD) WiFi Password`
   - Press Enter
   - Type your password
   - Press Enter to confirm

5. **Set Debug Mode**:
   - Highlight `(DEBUG_MODE) Debug Mode`
   - Press Enter
   - Type `1` (or `2` for web logger)
   - Press Enter to confirm

6. **Enable mDNS** (Optional):
   - Press Esc to go back
   - Navigate to: Component config → mDNS
   - Enable `[*] mDNS`
   - Press Esc to go back

7. **Save and Exit**:
   - Press `S` to save
   - Press `Q` to quit

## Do You Need to Rebuild?

### ✅ YES - Rebuild Required After:
- Changing WiFi SSID/Password
- Changing Debug Mode
- Enabling/Disabling mDNS
- Any configuration changes

### ❌ NO - Rebuild NOT Required After:
- Just viewing configuration
- Saving without changes

## Rebuild Process

After making configuration changes:

```bash
# Option 1: Full rebuild (recommended after config changes)
idf.py build

# Option 2: Clean build (if you have issues)
idf.py fullclean
idf.py build
```

## Verification

After configuration, verify your settings:

1. **Check sdkconfig file** (in project root):
   ```bash
   # Look for these lines:
   CONFIG_WIFI_SSID="your_ssid"
   CONFIG_WIFI_PASSWORD="your_password"
   CONFIG_DEBUG_MODE=1
   CONFIG_MDNS_MAX_SERVICES=10
   ```

2. **Or view in menuconfig again**:
   ```bash
   idf.py menuconfig
   # Navigate to WearableTagUWB Configuration
   # Verify your settings are saved
   ```

## Quick Reference

| Setting | Location | Required | Default |
|---------|----------|----------|---------|
| WiFi SSID | WearableTagUWB Config | ✅ Yes | "myssid" |
| WiFi Password | WearableTagUWB Config | ✅ Yes | "mypassword" |
| Debug Mode | WearableTagUWB Config | ❌ No | 1 |
| mDNS Hostname | WearableTagUWB Config | ❌ No | "sprint-tag" |
| Enable mDNS | Component config → mDNS | ❌ No | Disabled |

## Troubleshooting

### Configuration Not Saving
- Make sure you press `S` before `Q`
- Check file permissions on `sdkconfig`

### WiFi Not Connecting
- Verify SSID is correct (case-sensitive)
- Verify password is correct
- Check that WiFi is 2.4GHz (ESP32-S3 doesn't support 5GHz)
- Check WiFi security (WPA2/WPA recommended)

### Build Fails After Config Change
- Run `idf.py fullclean`
- Then `idf.py build`
