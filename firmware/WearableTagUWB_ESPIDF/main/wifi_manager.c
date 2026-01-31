#include "wifi_manager.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include <string.h>

static const char *TAG = "wifi_mgr";
static esp_netif_t *sta_netif = NULL;
static esp_netif_t *ap_netif = NULL;
static bool wifi_connected = false;
static wifi_status_t current_status = WIFI_FAILED;

static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_STA_START:
                esp_wifi_connect();
                ESP_LOGI(TAG, "STA started, connecting...");
                break;
            case WIFI_EVENT_STA_CONNECTED:
                ESP_LOGI(TAG, "STA connected to AP");
                break;
            case WIFI_EVENT_STA_DISCONNECTED:
                ESP_LOGI(TAG, "STA disconnected");
                wifi_connected = false;
                if (current_status == WIFI_CONNECTED_STA) {
                    // Try to reconnect
                    esp_wifi_connect();
                }
                break;
            case WIFI_EVENT_AP_START:
                ESP_LOGI(TAG, "AP started");
                break;
            case WIFI_EVENT_AP_STACONNECTED:
                ESP_LOGI(TAG, "Station connected to AP");
                break;
            default:
                break;
        }
    } else if (event_base == IP_EVENT) {
        if (event_id == IP_EVENT_STA_GOT_IP) {
            ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
            ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
            wifi_connected = true;
            current_status = WIFI_CONNECTED_STA;
        }
    }
}

wifi_status_t wifi_manager_init(const char* ssid, const char* password)
{
    ESP_LOGI(TAG, "Initializing WiFi manager...");

    // Initialize NVS (required for WiFi)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize network interface
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Create STA interface
    sta_netif = esp_netif_create_default_wifi_sta();
    assert(sta_netif);

    // Create AP interface (for fallback)
    ap_netif = esp_netif_create_default_wifi_ap();
    assert(ap_netif);

    // Initialize WiFi
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // Register event handlers
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        NULL));

    // Set WiFi mode to STA+AP
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));

    // Configure STA
    wifi_config_t wifi_config_sta = {0};
    strncpy((char*)wifi_config_sta.sta.ssid, ssid, sizeof(wifi_config_sta.sta.ssid) - 1);
    strncpy((char*)wifi_config_sta.sta.password, password, sizeof(wifi_config_sta.sta.password) - 1);
    wifi_config_sta.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config_sta));

    // Configure AP (fallback)
    wifi_config_t wifi_config_ap = {
        .ap = {
            .ssid = "sprint-tag-debug",
            .password = "",
            .ssid_len = strlen("sprint-tag-debug"),
            .channel = 1,
            .authmode = WIFI_AUTH_OPEN,
            .max_connection = 4
        }
    };
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config_ap));

    // Start WiFi
    ESP_ERROR_CHECK(esp_wifi_start());

    // Wait for connection (with timeout)
    int retries = 20;  // 10 seconds
    while (retries > 0 && !wifi_connected) {
        vTaskDelay(500 / portTICK_PERIOD_MS);
        retries--;
    }

    if (wifi_connected) {
        ESP_LOGI(TAG, "WiFi STA connected successfully");
        return WIFI_CONNECTED_STA;
    }

    // STA failed, AP is already running as fallback
    ESP_LOGW(TAG, "WiFi STA connection failed, AP fallback active");
    current_status = WIFI_CONNECTED_AP;
    return WIFI_CONNECTED_AP;
}

esp_err_t wifi_manager_get_ip(char* ip_str, size_t len)
{
    if (current_status == WIFI_CONNECTED_STA && sta_netif) {
        esp_netif_ip_info_t ip_info;
        if (esp_netif_get_ip_info(sta_netif, &ip_info) == ESP_OK) {
            snprintf(ip_str, len, IPSTR, IP2STR(&ip_info.ip));
            return ESP_OK;
        }
    } else if (current_status == WIFI_CONNECTED_AP && ap_netif) {
        esp_netif_ip_info_t ip_info;
        if (esp_netif_get_ip_info(ap_netif, &ip_info) == ESP_OK) {
            snprintf(ip_str, len, IPSTR, IP2STR(&ip_info.ip));
            return ESP_OK;
        }
    }
    return ESP_FAIL;
}

bool wifi_manager_is_connected(void)
{
    return wifi_connected || (current_status == WIFI_CONNECTED_AP);
}
