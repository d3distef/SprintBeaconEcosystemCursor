#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

// Start OTA server (only call after button hold detected)
// Returns server handle on success, NULL on failure
httpd_handle_t ota_server_start(void);

// Stop OTA server
void ota_server_stop(httpd_handle_t server);

// Check if OTA is active
bool ota_is_active(void);
