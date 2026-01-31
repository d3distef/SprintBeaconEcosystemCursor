#include "web_server.h"
#include "esp_log.h"
#include "esp_http_server.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <string.h>
#include <sys/time.h>

static const char *TAG = "web_server";

#if CONFIG_DEBUG_MODE == 2
// Log buffer for web streaming
#define MAX_LOG_LINES 100
#define MAX_LOG_LINE_LEN 256

typedef struct {
    char lines[MAX_LOG_LINES][MAX_LOG_LINE_LEN];
    int head;
    int count;
    SemaphoreHandle_t mutex;
} log_buffer_t;

static log_buffer_t log_buf = {0};

static void log_buffer_init(void)
{
    log_buf.mutex = xSemaphoreCreateMutex();
    assert(log_buf.mutex);
    log_buf.head = 0;
    log_buf.count = 0;
}

static void log_buffer_add(const char* line)
{
    if (xSemaphoreTake(log_buf.mutex, portMAX_DELAY) == pdTRUE) {
        int idx = (log_buf.head + log_buf.count) % MAX_LOG_LINES;
        strncpy(log_buf.lines[idx], line, MAX_LOG_LINE_LEN - 1);
        log_buf.lines[idx][MAX_LOG_LINE_LEN - 1] = '\0';
        
        if (log_buf.count < MAX_LOG_LINES) {
            log_buf.count++;
        } else {
            log_buf.head = (log_buf.head + 1) % MAX_LOG_LINES;
        }
        xSemaphoreGive(log_buf.mutex);
    }
}

// SSE handler for /log endpoint
static esp_err_t log_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/event-stream");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(req, "Connection", "keep-alive");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    char resp[512];
    int last_sent = 0;

    while (1) {
        if (xSemaphoreTake(log_buf.mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            int to_send = log_buf.count - last_sent;
            if (to_send > 0) {
                for (int i = 0; i < to_send; i++) {
                    int idx = (log_buf.head + last_sent + i) % MAX_LOG_LINES;
                    snprintf(resp, sizeof(resp), "data: %s\n\n", log_buf.lines[idx]);
                    httpd_resp_send_chunk(req, resp, strlen(resp));
                }
                last_sent += to_send;
            }
            xSemaphoreGive(log_buf.mutex);
        }

        // Check if client disconnected
        if (httpd_req_get_hdr_value_len(req, "Host") == 0) {
            break;
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }

    return ESP_OK;
}
#endif

// Health endpoint
static esp_err_t health_handler(httpd_req_t *req)
{
    const char* resp = "{\"status\":\"ok\"}\n";
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

httpd_handle_t web_server_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 10;
    config.max_open_sockets = 7;

    httpd_handle_t server = NULL;
    if (httpd_start(&server, &config) == ESP_OK) {
        ESP_LOGI(TAG, "Web server started");

        // Register /health endpoint
        httpd_uri_t health_uri = {
            .uri = "/health",
            .method = HTTP_GET,
            .handler = health_handler,
        };
        httpd_register_uri_handler(server, &health_uri);

#if CONFIG_DEBUG_MODE == 2
        // Register /log endpoint (SSE streaming)
        log_buffer_init();
        httpd_uri_t log_uri = {
            .uri = "/log",
            .method = HTTP_GET,
            .handler = log_handler,
        };
        httpd_register_uri_handler(server, &log_uri);
        ESP_LOGI(TAG, "Web logger enabled at /log");
#endif

        return server;
    }

    ESP_LOGE(TAG, "Failed to start web server");
    return NULL;
}

void web_server_stop(httpd_handle_t server)
{
    if (server) {
        httpd_stop(server);
        ESP_LOGI(TAG, "Web server stopped");
    }
}

void web_log_add(const char* line)
{
#if CONFIG_DEBUG_MODE == 2
    log_buffer_add(line);
#endif
}
