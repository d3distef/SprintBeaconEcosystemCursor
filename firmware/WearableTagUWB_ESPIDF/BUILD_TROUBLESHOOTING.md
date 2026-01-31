# Build Troubleshooting

## ELF File Missing After Build

If you see "Project build complete" but the ELF file is missing:

### Solution 1: Clean and Rebuild

```bash
idf.py fullclean
idf.py build
```

### Solution 2: Check for Linker Errors

Even if the build says "complete", there might be linker errors. Check the build output for:
- "undefined reference" errors
- Missing symbols
- Linker warnings

### Solution 3: Verify Build Actually Completed

Look for this line in the build output:
```
[####] Linking C executable WearableTagUWB.elf
```

If you don't see this, the linking step failed.

### Solution 4: Check Component Dependencies

Make sure all used components are listed in `main/CMakeLists.txt`:
- `spiffs` (for SPIFFS filesystem)
- `app_update` (for OTA)
- `esp_http_server` (for web server)
- etc.

### Solution 5: Check for Missing Source Files

Verify all source files listed in `main/CMakeLists.txt` exist:
- `app_main.c`
- `wifi_manager.c`
- `web_server.c`
- etc.

## Common Issues

### SPIFFS Not Found
- Add `spiffs` to `PRIV_REQUIRES` in `main/CMakeLists.txt`
- Enable SPIFFS in menuconfig: Component config → SPIFFS Configuration

### Missing Headers
- These are usually IntelliSense errors, not build errors
- The actual build should work if components are properly listed
- Reload VS Code with ESP-IDF extension active

### Linker Errors
- Check that all function implementations exist
- Verify all includes are correct
- Make sure no circular dependencies
