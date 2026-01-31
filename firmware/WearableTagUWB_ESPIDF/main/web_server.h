#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

// Start web server (with /health and /log endpoints)
// Returns server handle on success, NULL on failure
httpd_handle_t web_server_start(void);

// Stop web server
void web_server_stop(httpd_handle_t server);

// Add a log line to the web logger (only if DEBUG_MODE == 2)
void web_log_add(const char* line);
