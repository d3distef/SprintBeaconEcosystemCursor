#pragma once

#include "esp_err.h"
#include <stdbool.h>

// WiFi connection result
typedef enum {
    WIFI_CONNECTED_STA,
    WIFI_CONNECTED_AP,
    WIFI_FAILED
} wifi_status_t;

// Initialize WiFi (STA first, AP fallback)
// Returns WIFI_CONNECTED_STA if STA connected, WIFI_CONNECTED_AP if AP created, WIFI_FAILED otherwise
wifi_status_t wifi_manager_init(const char* ssid, const char* password);

// Get current IP address (STA or AP)
esp_err_t wifi_manager_get_ip(char* ip_str, size_t len);

// Check if WiFi is connected
bool wifi_manager_is_connected(void);
