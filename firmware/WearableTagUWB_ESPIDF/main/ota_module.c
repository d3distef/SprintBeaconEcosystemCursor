#include "ota_module.h"
#include "esp_log.h"
#include "esp_http_server.h"
#include "esp_ota_ops.h"
#include "esp_app_format.h"
#include <string.h>

static const char *TAG = "ota";
static httpd_handle_t ota_server = NULL;
static bool ota_active = false;

// OTA upload handler
static esp_err_t ota_upload_handler(httpd_req_t *req)
{
    char ota_buf[1024];
    esp_ota_handle_t ota_handle = 0;
    const esp_partition_t *update_partition = NULL;
    int content_length = req->content_len;
    int content_received = 0;
    bool image_header_was_checked = false;

    ESP_LOGI(TAG, "OTA update started, size: %d", content_length);

    update_partition = esp_ota_get_next_update_partition(NULL);
    if (update_partition == NULL) {
        ESP_LOGE(TAG, "No OTA partition found");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "No OTA partition");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Writing to partition subtype %d at offset 0x%x",
             update_partition->subtype, update_partition->address);

    esp_err_t err = esp_ota_begin(update_partition, OTA_SIZE_UNKNOWN, &ota_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_begin failed: %s", esp_err_to_name(err));
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA begin failed");
        return ESP_FAIL;
    }

    while (content_received < content_length) {
        int recv_len = httpd_req_recv(req, ota_buf, sizeof(ota_buf));
        if (recv_len < 0) {
            if (recv_len == HTTPD_SOCK_ERR_TIMEOUT) {
                continue;
            }
            ESP_LOGE(TAG, "OTA receive failed");
            esp_ota_abort(ota_handle);
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Receive failed");
            return ESP_FAIL;
        }

        if (!image_header_was_checked) {
            esp_app_desc_t new_app_info;
            if (recv_len > sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t)) {
                memcpy(&new_app_info, &ota_buf[sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t)], sizeof(esp_app_desc_t));
                ESP_LOGI(TAG, "New firmware version: %s", new_app_info.version);
                image_header_was_checked = true;
            }
        }

        err = esp_ota_write(ota_handle, ota_buf, recv_len);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "esp_ota_write failed: %s", esp_err_to_name(err));
            esp_ota_abort(ota_handle);
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Write failed");
            return ESP_FAIL;
        }

        content_received += recv_len;
        ESP_LOGI(TAG, "Progress: %d%%", (content_received * 100) / content_length);
    }

    err = esp_ota_end(ota_handle);
    if (err != ESP_OK) {
        if (err == ESP_ERR_OTA_VALIDATE_FAILED) {
            ESP_LOGE(TAG, "Image validation failed");
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Image validation failed");
        } else {
            ESP_LOGE(TAG, "esp_ota_end failed: %s", esp_err_to_name(err));
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA end failed");
        }
        return ESP_FAIL;
    }

    err = esp_ota_set_boot_partition(update_partition);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_ota_set_boot_partition failed: %s", esp_err_to_name(err));
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Set boot partition failed");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "OTA update successful, rebooting...");
    httpd_resp_sendstr(req, "{\"status\":\"ok\",\"message\":\"Update successful, rebooting...\"}\n");
    
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    esp_restart();

    return ESP_OK;
}

httpd_handle_t ota_server_start(void)
{
    if (ota_server != NULL) {
        ESP_LOGW(TAG, "OTA server already running");
        return ota_server;
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 5;

    if (httpd_start(&ota_server, &config) == ESP_OK) {
        httpd_uri_t ota_uri = {
            .uri = "/ota",
            .method = HTTP_POST,
            .handler = ota_upload_handler,
        };
        httpd_register_uri_handler(ota_server, &ota_uri);
        
        ota_active = true;
        ESP_LOGI(TAG, "OTA server started at /ota");
        return ota_server;
    }

    ESP_LOGE(TAG, "Failed to start OTA server");
    return NULL;
}

void ota_server_stop(httpd_handle_t server)
{
    if (server && server == ota_server) {
        httpd_stop(ota_server);
        ota_server = NULL;
        ota_active = false;
        ESP_LOGI(TAG, "OTA server stopped");
    }
}

bool ota_is_active(void)
{
    return ota_active;
}
