# Fix Build Cache Error

## Problem
The build directory contains stale CMake cache from a different project, causing configuration errors.

## Solution: Clean Build Directory

### Option 1: Using ESP-IDF Command (Recommended)

1. **Open ESP-IDF Terminal** in VS Code:
   - Press `Ctrl+Shift+P`
   - Type: `ESP-IDF: Open ESP-IDF Terminal`
   - Select it

2. **Navigate to project directory** (if not already there):
   ```powershell
   cd "C:\Sprint Beacon\firmware\WearableTagUWB_ESPIDF"
   ```

3. **Run fullclean**:
   ```powershell
   idf.py fullclean
   ```

4. **Set target** (if needed):
   ```powershell
   idf.py set-target esp32s3
   ```

5. **Now try menuconfig again**:
   ```powershell
   idf.py menuconfig
   ```

### Option 2: Manual Cleanup (If Option 1 doesn't work)

1. **Close VS Code completely** (to release file locks)

2. **Open File Explorer** and navigate to:
   ```
   C:\Sprint Beacon\firmware\WearableTagUWB_ESPIDF
   ```

3. **Delete the `build` folder**:
   - Right-click on `build` folder
   - Select "Delete"
   - If it says files are in use, restart your computer or use Unlocker tool

4. **Reopen VS Code** and try menuconfig again

### Option 3: Using PowerShell (Run as Administrator)

1. **Close VS Code**

2. **Open PowerShell as Administrator**

3. **Run**:
   ```powershell
   cd "C:\Sprint Beacon\firmware\WearableTagUWB_ESPIDF"
   Remove-Item -Recurse -Force build -ErrorAction SilentlyContinue
   ```

4. **Reopen VS Code**

## After Cleaning

Once the build directory is cleaned:

1. **Set target**:
   ```powershell
   idf.py set-target esp32s3
   ```

2. **Open menuconfig**:
   ```powershell
   idf.py menuconfig
   ```

3. **Configure WiFi and debug settings** (see CONFIGURATION_GUIDE.md)

4. **Build**:
   ```powershell
   idf.py build
   ```

## Why This Happens

The build directory contains CMake cache files that reference the original project path. When you copy or move a project, these cache files still point to the old location, causing conflicts.

## Prevention

Always use `idf.py fullclean` when:
- Moving a project to a new location
- Copying a project
- Switching between different ESP-IDF projects
- Getting CMake cache errors
